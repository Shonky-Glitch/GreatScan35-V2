package com.greatscan.app

/** A failed probe conceals gauges, but a healthy existing document survives reconnects. */
object PageRecovery {
    enum class Action { WAIT, LOAD, KEEP_LOADING, SHOW }

    fun decide(reachable: Boolean, networkChanged: Boolean, loaded: Boolean, loading: Boolean): Action = when {
        !reachable -> Action.WAIT
        networkChanged || (!loaded && !loading) -> Action.LOAD
        loaded -> Action.SHOW
        else -> Action.KEEP_LOADING
    }
}
