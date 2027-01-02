# PlatformIO script: the firmware is published, so the folders of whoever builds it must not be in it.
import os

Import("env")  # noqa: F821

project = env.subst("$PROJECT_DIR")  # noqa: F821
for folder, name in ((os.path.expanduser("~"), "home"), (os.path.dirname(project), "project")):  # the last one that fits wins
    for path in {folder, folder.replace("\\", "/")}:
        env.Append(CCFLAGS=["-fmacro-prefix-map=%s=%s" % (path, name)])  # noqa: F821
