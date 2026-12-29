source [file join [file dirname [info script]] lab-pair.tcl]
set mode [lindex $argv 0]
if {$mode ni {{} ok fail uncaught cancel}} {
    error "Choose ok, fail, uncaught or cancel"
}
rpcSubscriber
puts "receiver ready"
if {$mode eq "cancel"} {
    puts "cancelling before sender"
    scancel
} elseif {$mode eq "uncaught"} {
    start_second $mode
} elseif {[catch {start_second $mode} reason]} {
    puts "second start failed: $reason"
    puts "receiver still running"
} else {
    puts "pair ready"
}
