foreach(example_name basic_repair streaming_llm agent_tool_call)
    add_executable(${example_name} ${example_name}.cpp)
    target_link_libraries(${example_name} PRIVATE mljsonrepair)
endforeach()
