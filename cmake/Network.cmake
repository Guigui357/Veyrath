# ENet 1.3.18, fontes originais para os três alvos POSIX. Licença MIT incluída.
set(E third_party/enet)
add_library(voxel_enet STATIC
    ${E}/callbacks.c ${E}/compress.c ${E}/host.c ${E}/list.c
    ${E}/packet.c ${E}/peer.c ${E}/protocol.c ${E}/unix.c)
set_target_properties(voxel_enet PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(voxel_enet PUBLIC ${E}/include)
target_compile_definitions(voxel_enet PRIVATE HAS_FCNTL=1 HAS_POLL=1
    HAS_GETADDRINFO=1 HAS_GETNAMEINFO=1 HAS_INET_PTON=1 HAS_INET_NTOP=1
    HAS_MSGHDR_FLAGS=1 HAS_SOCKLEN_T=1)

add_library(voxel_network INTERFACE)
target_include_directories(voxel_network INTERFACE src)
target_compile_features(voxel_network INTERFACE cxx_std_20)
target_link_libraries(voxel_network INTERFACE voxel_enet)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(CTest)
    add_executable(VeyrathServer src/server.cpp)
    target_link_libraries(VeyrathServer PRIVATE voxel_network)
    target_compile_options(VeyrathServer PRIVATE -Wall -Wextra -Wpedantic)
    if(BUILD_TESTING)
        add_executable(VeyrathNetworkTests tests/network.cpp)
        target_link_libraries(VeyrathNetworkTests PRIVATE voxel_network)
        target_compile_options(VeyrathNetworkTests PRIVATE -Wall -Wextra -Wpedantic)
        add_test(NAME multiplayer COMMAND VeyrathNetworkTests)
        set_tests_properties(multiplayer PROPERTIES TIMEOUT 35)
    endif()
endif()

# O controlador usa só C++20 e pode ser testado também no servidor dedicado.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND BUILD_TESTING)
    add_executable(VeyrathPlayerTests tests/player.cpp)
    target_compile_features(VeyrathPlayerTests PRIVATE cxx_std_20)
    target_include_directories(VeyrathPlayerTests PRIVATE src)
    target_compile_options(VeyrathPlayerTests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME player COMMAND VeyrathPlayerTests)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND BUILD_TESTING)
    add_executable(VeyrathSurvivalTests tests/survival.cpp)
    target_compile_features(VeyrathSurvivalTests PRIVATE cxx_std_20)
    target_include_directories(VeyrathSurvivalTests PRIVATE src)
    target_compile_options(VeyrathSurvivalTests PRIVATE -UNDEBUG)
    add_test(NAME survival COMMAND VeyrathSurvivalTests)
endif()
