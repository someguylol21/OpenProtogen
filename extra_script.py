import os
Import("env")

env.Replace(COMPILATIONDB_INCLUDE_TOOLCHAIN=True)

if not env.IsIntegrationDump() and "compiledb" not in COMMAND_LINE_TARGETS:
    env.Execute("pio run -t compiledb")