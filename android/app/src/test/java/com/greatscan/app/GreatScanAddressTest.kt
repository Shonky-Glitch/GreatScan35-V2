package com.greatscan.app

import org.junit.Assert.*
import org.junit.Test

class GreatScanAddressTest {
    @Test fun acceptsOnlyExactLocalHttpOrigin() {
        listOf("http://192.168.8.1/", "http://192.168.8.1:80/api/status", "http://192.168.8.1/#dtc")
            .forEach { assertTrue(it, GreatScanAddress.trusted(it)) }
        listOf(null, "https://192.168.8.1/", "http://192.168.8.1:8080/",
            "http://192.168.8.1.evil.example/", "http://192.168.8.1@evil.example/",
            "http://user@192.168.8.1/", "http://192.168.8.10/", "http://3232237569/",
            "file:///etc/passwd", "javascript:alert(1)", "//192.168.8.1/", "not a URL")
            .forEach { assertFalse(it, GreatScanAddress.trusted(it)) }
    }

    @Test fun externalHandoffExcludesPrivilegedSchemes() {
        assertTrue(GreatScanAddress.externalWeb("https://example.com/reference"))
        listOf("intent://example", "javascript:alert(1)", "file:///test", "data:text/html,test", "/reference")
            .forEach { assertFalse(it, GreatScanAddress.externalWeb(it)) }
    }
}
