#!/bin/bash
mkdir -p build

echo "Compiling Exchange Simulator..."
g++ -std=c++17 -O3 -pthread -I include -I src \
    src/server/exchange_simulator.cpp src/server/tick_generator.cpp \
    -o build/exchange_simulator

echo "Compiling Feed Handler..."
g++ -std=c++17 -O3 -pthread -I include -I src \
    src/client/feed_handler.cpp src/client/socket.cpp src/client/parser.cpp src/client/visualizer.cpp \
    -o build/feed_handler

echo "Build complete."
