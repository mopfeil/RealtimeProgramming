#!/bin/sh
# Builds the C client, starts the Python echo servers and measures all modes.
set -e
cd "$(dirname "$0")"
cc -O2 -Wall -o rtt_client rtt_client.c
python3 echo_server.py 5005 > /dev/null & S1=$!
python3 echo_server.py --unix /tmp/ex26.sock > /dev/null & S2=$!
trap 'kill $S1 $S2' EXIT
sleep 0.5
./rtt_client udp   127.0.0.1 5005 2000 1000
./rtt_client tcp   127.0.0.1 5005 2000 1000
./rtt_client unix  /tmp/ex26.sock 2000 1000
./rtt_client nagle 127.0.0.1 5005 200 1000
