proc start_second {mode} {
    if {$mode in {fail uncaught}} {
        # The first receiver already owns this instance name.
        rpcSubscriber
    } else {
        rpcPublisher
    }
}
