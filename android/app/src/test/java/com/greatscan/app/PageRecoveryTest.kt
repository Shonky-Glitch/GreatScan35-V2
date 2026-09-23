package com.greatscan.app

import org.junit.Assert.assertEquals
import org.junit.Test
import com.greatscan.app.PageRecovery.Action.*

class PageRecoveryTest {
    @Test fun startupLoadsOnlyAfterWifiProbeSucceeds() {
        assertEquals(WAIT, PageRecovery.decide(false, true, false, false))
        assertEquals(LOAD, PageRecovery.decide(true, true, false, false))
        assertEquals(KEEP_LOADING, PageRecovery.decide(true, false, false, true))
        assertEquals(SHOW, PageRecovery.decide(true, false, true, false))
    }

    @Test fun outageAndResumePreserveHealthyDocumentOnSameNetwork() {
        assertEquals(WAIT, PageRecovery.decide(false, false, true, false))
        repeat(20) { assertEquals(SHOW, PageRecovery.decide(true, false, true, false)) }
    }

    @Test fun newNetworkReplacesOldSocketsEvenWhenPageWasLoaded() {
        assertEquals(LOAD, PageRecovery.decide(true, true, true, false))
    }

    @Test fun failedMainDocumentCanBeRetried() {
        assertEquals(LOAD, PageRecovery.decide(true, false, false, false))
    }
}
