cmake_minimum_required(VERSION 3.10)
project(MarketDataFeedHandler)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -pthread -Wall")

# Include directories
include_directories(include)
include_directories(src)

# Server Source
set(SERVER_SRC
    src/server/exchange_simulator.cpp
    src/server/tick_generator.cpp
)

# Client Source
set(CLIENT_SRC
    src/client/feed_handler.cpp
    src/client/socket.cpp
    src/client/parser.cpp
    src/client/visualizer.cpp
)

# Executables
add_executable(exchange_simulator ${SERVER_SRC})
add_executable(feed_handler ${CLIENT_SRC})
