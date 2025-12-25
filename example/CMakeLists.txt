add_executable(Server Server.cpp)
target_link_libraries(Server ModernWebServer pthread mysqlclient)


add_executable(testReactors testReactors.cpp)
target_link_libraries(testReactors PRIVATE ModernWebServer)

add_executable(testlog testlog.cpp)
target_link_libraries(testlog PRIVATE ModernWebServer)

add_executable(testMysqlPool testMysqlPool.cpp)
target_link_libraries(testMysqlPool PRIVATE ModernWebServer)