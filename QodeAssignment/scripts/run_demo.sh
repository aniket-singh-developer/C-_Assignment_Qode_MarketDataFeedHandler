#!/bin/bash
# Start server in background
./scripts/run_server.sh &
SERVER_PID=$!

echo "Server started with PID $SERVER_PID"
sleep 1

# Start client
./scripts/run_client.sh

# Cleanup
kill $SERVER_PID
