# Step 1 of the Arduino removal (see feature/remove-arduino): only the
# bring-up stub + the framework-agnostic version marker are registered here.
# main.cpp and the rest of src/ still depend on Arduino and aren't migrated
# yet -- registering them would break this build. Replace this file's
# contents with the full src/ tree once that migration lands.
idf_component_register(
    SRCS
        "version.c"
        "_bringup/app_main_stub.c"
    INCLUDE_DIRS
        "."
)
