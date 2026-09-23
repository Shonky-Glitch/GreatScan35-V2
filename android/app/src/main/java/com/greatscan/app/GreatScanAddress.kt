package com.greatscan.app

import java.net.URI

/** One trust boundary for navigation, subresources, and connection probes. */
object GreatScanAddress {
    const val BASE = "http://192.168.8.1/"
    const val PROBE = BASE + "manifest.json"

    fun trusted(url: String?): Boolean = runCatching {
        val uri = URI(url ?: return false)
        uri.scheme.equals("http", true) && uri.host == "192.168.8.1" &&
            uri.port in listOf(-1, 80) && uri.rawUserInfo == null
    }.getOrDefault(false)

    fun externalWeb(url: String): Boolean = runCatching {
        val uri = URI(url)
        uri.scheme.lowercase() in listOf("http", "https") && !uri.host.isNullOrEmpty() &&
            uri.rawUserInfo == null
    }.getOrDefault(false)
}
