project(NDS)

target_sources(${PROJECT_NAME} PRIVATE
    ARM7.cpp
    ArmInstructions.cpp
    ArmRegisters.cpp
    ThumbInstructions.cpp
)
