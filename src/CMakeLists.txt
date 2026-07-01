project(NDS)

target_sources(${PROJECT_NAME} PRIVATE
    main.cpp
)

add_subdirectory(ARM)
add_subdirectory(Memory)
add_subdirectory(System)
