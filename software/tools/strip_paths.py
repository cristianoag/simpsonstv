"""Keep local directories (and the user name) out of distributed binaries."""

Import("env")

for variable, label in (("PROJECT_CORE_DIR", "platformio"), ("PROJECT_DIR", "software")):
    path = env.subst("$" + variable)
    for prefix in {path, path.replace("\\", "/")}:
        env.Append(CCFLAGS=["-ffile-prefix-map=%s=%s" % (prefix, label)])
