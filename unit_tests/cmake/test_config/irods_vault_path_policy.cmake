set(IRODS_TEST_TARGET irods_vault_path_policy)

set(IRODS_TEST_SOURCE_FILES ${CMAKE_CURRENT_SOURCE_DIR}/src/test_vault_path_policy.cpp)

# irods_server provides physPath.cpp (setPathForRandomScheme) and objInfo.h
set(IRODS_TEST_LINK_LIBRARIES irods_common
                              irods_server
                              fmt::fmt)

# Enable the test-only style accessor in physPath.cpp so we can exercise
# each branch of setPathForRandomScheme without a running iRODS server.
set(IRODS_TEST_COMPILE_DEFINITIONS IRODS_PHYSPATH_TEST_SET_STYLE)
