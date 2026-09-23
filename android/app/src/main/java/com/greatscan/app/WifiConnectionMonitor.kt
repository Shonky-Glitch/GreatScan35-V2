package com.greatscan.app

import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.os.Handler
import android.os.Looper
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.Executors

/** Observes existing Wi-Fi connections; never changes the phone's selected/default network. */
class WifiConnectionMonitor(
    private val manager: ConnectivityManager,
    private val report: (Network?, String) -> Unit
) {
    private val main = Handler(Looper.getMainLooper())
    private val worker = Executors.newSingleThreadExecutor()
    private var running = false
    private var generation = 0
    private var busy = false
    private var preferred: Network? = null
    private var callback: ConnectivityManager.NetworkCallback? = null
    private val tick = Runnable { check() }

    fun start() {
        if (running) return
        running = true
        generation++
        val listener = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) { main.post { retry() } }
            override fun onLost(network: Network) { main.post {
                if (running && network == preferred) {
                    preferred = null
                    report(null, "Wi-Fi connection lost")
                }
                retry()
            } }
        }
        // No INTERNET or VALIDATED requirement: the ESP access point is local-only.
        manager.registerNetworkCallback(NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI).build(), listener)
        callback = listener
        check()
    }

    fun retry() {
        if (!running) return
        main.removeCallbacks(tick)
        check()
    }

    private fun check() {
        if (!running || busy) return
        busy = true
        val epoch = generation
        val networks = manager.allNetworks.filter {
            val caps = manager.getNetworkCapabilities(it)
            caps?.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) == true &&
                caps.hasCapability(NetworkCapabilities.NET_CAPABILITY_NOT_VPN)
        }.sortedBy { if (it == preferred) 0 else 1 }
        worker.execute {
            var found: Network? = null
            var detail = "No connected Wi-Fi network"
            for (network in networks) {
                val result = probe(network)
                detail = result.second
                if (result.first) { found = network; break }
            }
            main.post {
                busy = false
                if (running && epoch == generation) {
                    preferred = found
                    report(found, detail)
                    main.removeCallbacks(tick)
                    main.postDelayed(tick, if (found == null) 2500L else 5000L)
                } else if (running) check()
            }
        }
    }

    private fun probe(network: Network): Pair<Boolean, String> {
        var connection: HttpURLConnection? = null
        return try {
            connection = network.openConnection(URL(GreatScanAddress.PROBE)) as HttpURLConnection
            connection.connectTimeout = 1800
            connection.readTimeout = 1800
            connection.instanceFollowRedirects = false
            connection.useCaches = false
            connection.setRequestProperty("Cache-Control", "no-cache")
            if (connection.responseCode != 200) false to "HTTP ${connection.responseCode}"
            else {
                // The existing small manifest avoids fetching the full dashboard or extra CAN data.
                val body = connection.inputStream.use { input ->
                    val bytes = ByteArray(8193)
                    var used = 0
                    while (used < bytes.size) {
                        val count = input.read(bytes, used, bytes.size - used)
                        if (count < 0) break
                        used += count
                    }
                    require(used <= 8192) { "Unexpected manifest size" }
                    String(bytes, 0, used, Charsets.UTF_8)
                }
                val match = JSONObject(body).optString("name").contains("GreatScan", true)
                match to if (match) "HTTP 200 / GreatScan found" else "Unexpected device response"
            }
        } catch (error: Exception) {
            false to "${error.javaClass.simpleName}: ${error.message.orEmpty()}"
        } finally { connection?.disconnect() }
    }

    fun stop() {
        running = false
        generation++
        main.removeCallbacks(tick)
        callback?.let { manager.unregisterNetworkCallback(it) }
        callback = null
    }

    fun close() { stop(); worker.shutdownNow() }
}
