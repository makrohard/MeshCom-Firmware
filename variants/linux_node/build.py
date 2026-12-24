"""PlatformIO script of the linux_node environments: what platformio.ini cannot say.

1. The ESP32 Arduino core's own files (String, Print, Stream, IPAddress, WiFiClient, WiFiServer, WiFiUDP,
   FS.h) are copied, file by file and unchanged, from the framework package into the build folder and built
   there. The package's folders are never put on the include path: its Arduino.h and its other headers would
   hide this folder's.
2. The fetched libraries are not ours to read: their warnings are off. One of them, written for newlib's
   strchr(), needs -fpermissive against glibc's. MeshCom's own files and ours keep their warnings.
3. The program is called meshcom-node.
"""
import shutil
from pathlib import Path

Import("env")  # noqa: F821  (SCons builtin)

FRAMEWORK_FILES = {
    "cores/esp32": [
        "WString.h", "WString.cpp", "Print.h", "Print.cpp", "Printable.h", "Stream.h", "Stream.cpp",
        "StreamString.h", "StreamString.cpp", "IPAddress.h", "IPAddress.cpp", "WCharacter.h",
        "stdlib_noniso.h", "stdlib_noniso.c", "pgmspace.h", "binary.h",
        "cbuf.h", "cbuf.cpp", "Client.h", "Server.h", "Udp.h",
    ],
    "libraries/WiFi/src": [
        "WiFiClient.h", "WiFiClient.cpp", "WiFiServer.h", "WiFiServer.cpp", "WiFiUdp.h", "WiFiUdp.cpp",
    ],
    "libraries/FS/src": ["FS.h", "FSImpl.h"],
}


def copy_framework_files(env):
    package = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32"))
    copy = Path(env.subst("$BUILD_DIR")) / "arduino-esp32"
    copy.mkdir(parents=True, exist_ok=True)
    for folder, names in FRAMEWORK_FILES.items():
        for name in names:
            source, target = package / folder / name, copy / name
            if not target.exists() or target.read_bytes() != source.read_bytes():
                shutil.copyfile(source, target)
    return copy


def fetched_library(env, node):
    flags = ["-w"]
    if "SparkFun u-blox GNSS" in node.srcnode().get_path():
        flags.append("-fpermissive")
    return env.Object(node, CCFLAGS=env["CCFLAGS"] + flags)


env.AddBuildMiddleware(fetched_library, "*/libdeps/*")  # noqa: F821
copy = copy_framework_files(env)  # noqa: F821
env.Append(CPPPATH=[str(copy)])  # noqa: F821
env.Append(LIBS=[env.BuildLibrary(str(copy / "build"), str(copy))])  # noqa: F821
env.Replace(PROGNAME="meshcom-node")  # noqa: F821
