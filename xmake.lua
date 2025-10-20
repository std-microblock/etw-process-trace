set_project("etw-process-trace")

set_exceptions("cxx")
set_languages("c++2b")
set_warnings("all") 
add_rules("plugin.compile_commands.autoupdate", {outputdir = "build"})
add_rules("mode.releasedbg")

set_optimize("faster")
set_runtimes("static")

target("etw-process-trace")
    set_kind("binary")
    add_files("src/*.cc")
    set_encodings("utf-8")
    add_syslinks("wevtapi","Setupapi","Newdev")
    add_defines("UNICODE")
