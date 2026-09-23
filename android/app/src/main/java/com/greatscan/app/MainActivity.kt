package com.greatscan.app

import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.content.ActivityNotFoundException
import android.content.Intent
import android.graphics.Color
import android.net.ConnectivityManager
import android.net.Network
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.Settings
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import android.webkit.*
import android.widget.*
import android.window.OnBackInvokedDispatcher
import java.io.ByteArrayInputStream
import java.text.DateFormat
import java.util.Date

class MainActivity : Activity() {
    private lateinit var web: WebView
    private lateinit var root: FrameLayout
    private lateinit var connectionPanel: LinearLayout
    private lateinit var status: TextView
    private lateinit var hint: TextView
    private lateinit var debug: TextView
    private lateinit var retry: Button
    private lateinit var wifi: Button
    private lateinit var connectivity: ConnectivityManager
    private lateinit var monitor: WifiConnectionMonitor
    private val main = Handler(Looper.getMainLooper())
    private var foreground = false
    private var reachable = false
    private var loaded = false
    private var loading = false
    private var pageFailed = false
    private var bound: Network? = null
    private var pageNetwork: Network? = null
    private var immersive = false
    private var lastSuccess = "Never"
    private var lastError = "None"
    private var rendererGone = false
    private val popups = mutableSetOf<WebView>()
    private val loadTimeout = Runnable {
        if (loading) failPage("Page load timed out")
    }

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        connectivity = getSystemService(ConnectivityManager::class.java)
        immersive = getPreferences(MODE_PRIVATE).getBoolean("immersive", false)
        window.setDecorFitsSystemWindows(false)
        root = FrameLayout(this).apply { setBackgroundColor(Color.rgb(16, 24, 32)) }
        setContentView(root)
        root.setOnApplyWindowInsetsListener { view, insets ->
            val safe = insets.getInsets(WindowInsets.Type.systemBars() or
                WindowInsets.Type.displayCutout() or WindowInsets.Type.ime())
            view.setPadding(safe.left, safe.top, safe.right, safe.bottom)
            WindowInsets.CONSUMED
        }
        web = WebView(this).apply {
            setBackgroundColor(Color.rgb(16, 24, 32))
            overScrollMode = View.OVER_SCROLL_NEVER
            settings.apply {
                javaScriptEnabled = true
                domStorageEnabled = true
                allowFileAccess = false
                allowContentAccess = false
                mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
                useWideViewPort = true
                loadWithOverviewMode = true
                setSupportZoom(false)
                builtInZoomControls = false
                displayZoomControls = false
                javaScriptCanOpenWindowsAutomatically = false
                setSupportMultipleWindows(true)
                cacheMode = WebSettings.LOAD_DEFAULT
                textZoom = (resources.configuration.fontScale * 100).toInt().coerceIn(85, 200)
            }
        }
        WebView.setWebContentsDebuggingEnabled(BuildConfig.DEBUG)
        CookieManager.getInstance().setAcceptThirdPartyCookies(web, false)
        root.addView(web, FrameLayout.LayoutParams(-1, -1))
        configureWebClient()
        createOverlay()
        monitor = WifiConnectionMonitor(connectivity, ::onConnection)
        if (Build.VERSION.SDK_INT >= 33) {
            onBackInvokedDispatcher.registerOnBackInvokedCallback(
                OnBackInvokedDispatcher.PRIORITY_DEFAULT, ::handleBack)
        }
        showState(R.string.connecting, false)
        applyImmersive()
    }

    private fun configureWebClient() {
        web.webViewClient = object : WebViewClient() {
            override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
                val url = request.url.toString()
                if (GreatScanAddress.trusted(url)) return false
                if (request.isForMainFrame) openExternal(url)
                return true
            }

            override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? {
                if (GreatScanAddress.trusted(request.url.toString())) return null
                return WebResourceResponse("text/plain", "UTF-8", 403, "Blocked",
                    emptyMap(), ByteArrayInputStream(ByteArray(0)))
            }

            override fun onPageStarted(view: WebView, url: String?, favicon: android.graphics.Bitmap?) {
                if (!GreatScanAddress.trusted(url)) { view.stopLoading(); return }
                loading = true
                loaded = false
                pageFailed = false
                showState(R.string.loading, false)
                main.removeCallbacks(loadTimeout)
                main.postDelayed(loadTimeout, 15000)
            }

            override fun onPageFinished(view: WebView, url: String?) {
                if (!loading || pageFailed || !GreatScanAddress.trusted(url)) return
                main.removeCallbacks(loadTimeout)
                loading = false
                loaded = true
                if (reachable && foreground) showPage()
            }

            override fun onReceivedError(view: WebView, request: WebResourceRequest, error: WebResourceError) {
                if (request.isForMainFrame) failPage("WebView ${error.errorCode}: ${error.description}")
            }

            override fun onReceivedHttpError(view: WebView, request: WebResourceRequest, response: WebResourceResponse) {
                if (request.isForMainFrame) failPage("Page HTTP ${response.statusCode}")
            }

            override fun onReceivedSslError(view: WebView, handler: SslErrorHandler, error: android.net.http.SslError) {
                handler.cancel()
            }

            override fun onRenderProcessGone(view: WebView, detail: RenderProcessGoneDetail): Boolean {
                // Dispose of the dead renderer before recreating the container.
                rendererGone = true
                foreground = false
                monitor.stop()
                main.removeCallbacks(loadTimeout)
                (view.parent as? ViewGroup)?.removeView(view)
                view.destroy()
                recreate()
                return true
            }
        }
        web.webChromeClient = object : WebChromeClient() {
            override fun onCreateWindow(view: WebView, isDialog: Boolean, isUserGesture: Boolean, resultMsg: android.os.Message): Boolean {
                if (!isUserGesture) return false
                // A temporary, script-disabled WebView captures target=_blank for the browser.
                val popup = WebView(this@MainActivity)
                popups.add(popup)
                fun closePopup() { if (popups.remove(popup)) popup.destroy() }
                popup.webViewClient = object : WebViewClient() {
                    override fun shouldOverrideUrlLoading(v: WebView, request: WebResourceRequest): Boolean {
                        val url = request.url.toString()
                        if (GreatScanAddress.trusted(url)) web.loadUrl(url) else openExternal(url)
                        main.post { closePopup() }
                        return true
                    }
                }
                (resultMsg.obj as WebView.WebViewTransport).webView = popup
                resultMsg.sendToTarget()
                main.postDelayed({ closePopup() }, 10000)
                return true
            }
        }
    }

    private fun onConnection(network: Network?, detail: String) {
        if (!foreground) return
        if (network == null) {
            reachable = false
            if (bound != null) connectivity.bindProcessToNetwork(null)
            bound = null
            showState(if (loaded) R.string.reconnecting else R.string.waiting, true)
        } else {
            if (network != bound) {
                if (!connectivity.bindProcessToNetwork(network)) {
                    reachable = false
                    showState(R.string.waiting, true)
                    updateDebug("Wi-Fi binding failed")
                    return
                }
                bound = network
            }
            reachable = true
            lastSuccess = DateFormat.getTimeInstance().format(Date())
            val action = PageRecovery.decide(true, pageNetwork != network, loaded, loading)
            if (action == PageRecovery.Action.LOAD) {
                pageNetwork = network
                web.stopLoading()
                loading = true
                pageFailed = false
                showState(R.string.loading, false)
                web.loadUrl(GreatScanAddress.BASE)
            } else if (action == PageRecovery.Action.SHOW) showPage()
        }
        updateDebug(detail)
    }

    private fun failPage(error: String) {
        pageFailed = true
        loaded = false
        loading = false
        lastError = error
        main.removeCallbacks(loadTimeout)
        web.stopLoading()
        showState(R.string.waiting, true)
        updateDebug(error)
        // Recovery is driven by the monitor's bounded retry cadence, not WebView error callbacks.
    }

    private fun createOverlay() {
        connectionPanel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(dp(24), dp(20), dp(24), dp(20))
            setBackgroundColor(Color.rgb(16, 24, 32))
        }
        val scroll = ScrollView(this).apply { isFillViewport = true; addView(connectionPanel) }
        root.addView(scroll, FrameLayout.LayoutParams(-1, -1))
        fun label(text: Int, size: Float, color: Int = Color.rgb(244, 241, 232)) = TextView(this).apply {
            setText(text); textSize = size; gravity = Gravity.CENTER; setTextColor(color)
            setPadding(0, dp(8), 0, dp(8))
            connectionPanel.addView(this, LinearLayout.LayoutParams(-1, -2))
        }
        label(R.string.brand, 30f, Color.rgb(255, 176, 0))
        label(R.string.subtitle, 16f)
        status = label(R.string.connecting, 22f)
        hint = label(R.string.wifi_hint, 16f)
        retry = Button(this).apply {
            setText(R.string.retry)
            setOnClickListener { monitor.retry() }
        }
        connectionPanel.addView(retry, LinearLayout.LayoutParams(-1, -2))
        wifi = Button(this).apply {
            setText(R.string.wifi_settings)
            setOnClickListener { openWifi() }
        }
        connectionPanel.addView(wifi, LinearLayout.LayoutParams(-1, -2))
        label(R.string.back_hint, 13f)
        debug = label(R.string.connecting, 12f)
        debug.visibility = if (BuildConfig.DEBUG) View.VISIBLE else View.GONE
    }

    private fun showState(message: Int, actions: Boolean) {
        (connectionPanel.parent as View).visibility = View.VISIBLE
        web.visibility = View.INVISIBLE
        status.setText(message)
        hint.visibility = if (actions) View.VISIBLE else View.GONE
        retry.visibility = if (actions) View.VISIBLE else View.GONE
        wifi.visibility = if (actions) View.VISIBLE else View.GONE
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    private fun showPage() {
        (connectionPanel.parent as View).visibility = View.GONE
        web.visibility = View.VISIBLE
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    // Developer-only diagnostic output; intentionally kept in English.
    @SuppressLint("SetTextI18n")
    private fun updateDebug(detail: String) {
        if (BuildConfig.DEBUG) debug.text = "${GreatScanAddress.BASE}\n$detail\n" +
            "Page: ${if (loaded) "loaded" else if (loading) "loading" else "waiting"}\n" +
            "Last HTTP success: $lastSuccess\nLast page error: $lastError\n" +
            "Live data transport belongs to the ESP page."
    }

    private fun openExternal(url: String) {
        if (!GreatScanAddress.externalWeb(url)) return
        try { startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)).addCategory(Intent.CATEGORY_BROWSABLE)) }
        catch (_: ActivityNotFoundException) {
            Toast.makeText(this, R.string.browser_unavailable, Toast.LENGTH_LONG).show()
        }
    }

    private fun openWifi() { startActivity(Intent(Settings.ACTION_WIFI_SETTINGS)) }

    @Deprecated("Used by Android 11 and 12")
    override fun onBackPressed() { handleBack() }

    private fun handleBack() {
        val history = web.copyBackForwardList()
        if (loaded && history.currentIndex > 0 &&
            GreatScanAddress.trusted(history.getItemAtIndex(history.currentIndex - 1).url)) {
            web.goBack()
            return
        }
        AlertDialog.Builder(this).setTitle(R.string.options)
            .setItems(arrayOf(getString(if (immersive) R.string.fullscreen_off else R.string.fullscreen_on),
                getString(R.string.wifi_settings), getString(R.string.exit_app))) { _, option ->
                when (option) {
                    0 -> { immersive = !immersive
                        getPreferences(MODE_PRIVATE).edit().putBoolean("immersive", immersive).apply()
                        applyImmersive() }
                    1 -> openWifi()
                    2 -> AlertDialog.Builder(this).setMessage(R.string.exit_question)
                        .setNegativeButton(R.string.stay, null)
                        .setPositiveButton(R.string.exit_app) { _, _ -> finish() }.show()
                }
            }.setNegativeButton(android.R.string.cancel, null).show()
    }

    private fun applyImmersive() {
        window.insetsController?.apply {
            systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            if (immersive) hide(WindowInsets.Type.systemBars()) else show(WindowInsets.Type.systemBars())
        }
        root.requestApplyInsets()
    }

    override fun onStart() {
        super.onStart()
        foreground = true
        web.onResume()
        web.resumeTimers()
        // Conceal potentially stale gauges until the Wi-Fi-specific probe succeeds.
        showState(if (loaded) R.string.reconnecting else R.string.connecting, false)
        monitor.start()
    }

    override fun onStop() {
        foreground = false
        reachable = false
        monitor.stop()
        if (!rendererGone) {
            web.onPause()
            web.pauseTimers()
        }
        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        super.onStop()
    }

    override fun onDestroy() {
        main.removeCallbacksAndMessages(null)
        monitor.close()
        connectivity.bindProcessToNetwork(null)
        root.removeView(web)
        if (!rendererGone) web.destroy()
        popups.forEach { it.destroy() }
        popups.clear()
        super.onDestroy()
    }

    private fun dp(value: Int) = (value * resources.displayMetrics.density).toInt()
}
