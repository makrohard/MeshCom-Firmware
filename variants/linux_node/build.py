"""PlatformIO script of this folder's three environments: what platformio.ini cannot say.

linux_node
1. The ESP32 Arduino core's own files (String, Print, Stream, IPAddress, WiFiClient, WiFiServer, WiFiUDP,
   FS.h) are copied file by file from the framework package into the build folder, patched there as
   MeshCom's board builds patch the package itself (tools/arduino_esp32_patch.py; ours never touches it),
   and built. The package's folders are never on the include path: its headers would hide this folder's.
2. The fetched libraries are not ours to read: their warnings are off. One of them, written for newlib's
   strchr(), needs -fpermissive against glibc's. MeshCom's own files and ours keep their warnings.
3. The program is called meshcom-node.

linux_air
4. The program is called meshcom-air, and the environment builds a second one, meshcom-air-cable: the
   cable's own file with MeshCom's client side of the radio protocol (lib/external_radio_*).
5. The bridge's files under third_party are not ours to read either: their warnings are off.

native_softnode
6. The store's unit checks use Preferences, and that speaks String: the framework's String, Print and
   Stream files are copied as in 1 and built into the unit programs.
"""
import importlib.util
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
    # The same text whether or not a board build has patched the package in this PlatformIO folder before.
    spec = importlib.util.spec_from_file_location("p", env.subst("$PROJECT_DIR/tools/arduino_esp32_patch.py"))
    board = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(board)
    patches = {path: patch for _, path, patch in board.PATCHES}
    copy = Path(env.subst("$BUILD_DIR")) / "arduino-esp32"
    copy.mkdir(parents=True, exist_ok=True)
    for folder, names in FRAMEWORK_FILES.items():
        for name in names:
            text = (package / folder / name).read_text()
            text = patches.get(f"{folder}/{name}", str)(text)  # str: a file without a patch stays as it is
            if not (copy / name).exists() or (copy / name).read_text() != text:
                (copy / name).write_text(text)
    return copy


def without_warnings(env, node):
    flags = ["-w"]
    if "SparkFun u-blox GNSS" in node.srcnode().get_path():
        flags.append("-fpermissive")
    return env.Object(node, CCFLAGS=env["CCFLAGS"] + flags)


def cable_program(env):
    # Its own flags and include path: the bridge's copy of the protocol header must not hide MeshCom's.
    cable = env.Clone()
    cable.Append(CXXFLAGS=["-std=c++17"], CCFLAGS=["-O2", "-g", "-Wall", "-Wextra"],
                 CPPDEFINES=["NDEBUG", ("EXTERNAL_RADIO", 1)],  # the last as MeshCom's native_extradio
                 CPPPATH=["$PROJECT_DIR/lib/external_radio_protocol", "$PROJECT_DIR/lib/external_radio_tcp",
                          "$PROJECT_DIR/variants/linux_node/air/src"])
    sources = ["variants/linux_node/air/src/cable.cpp",
               "lib/external_radio_protocol/external_radio_protocol.cpp",
               "lib/external_radio_tcp/external_radio_tcp.cpp"]
    objects = [cable.Object("$BUILD_DIR/cable/" + Path(source).stem, "$PROJECT_DIR/" + source)
               for source in sources]
    return cable.Program("$BUILD_DIR/meshcom-air-cable", objects)


if env["PIOENV"] == "linux_node":  # noqa: F821
    env.AddBuildMiddleware(without_warnings, "*/libdeps/*")  # noqa: F821
    copy = copy_framework_files(env)  # noqa: F821
    env.Append(CPPPATH=[str(copy)])  # noqa: F821
    env.Append(LIBS=[env.BuildLibrary(str(copy / "build"), str(copy))])  # noqa: F821
    env.Replace(PROGNAME="meshcom-node")  # noqa: F821
elif env["PIOENV"] == "linux_air":  # noqa: F821
    env.AddBuildMiddleware(without_warnings, "*/third_party/*")  # noqa: F821
    env.Replace(PROGNAME="meshcom-air")  # noqa: F821
    Default(cable_program(env))  # noqa: F821
else:
    copy = copy_framework_files(env)  # noqa: F821
    env.Append(CPPPATH=[str(copy)])  # noqa: F821
    env.BuildSources(str(copy / "build"), str(copy),  # noqa: F821
                     "-<*> +<WString.cpp> +<stdlib_noniso.c> +<Print.cpp> +<Stream.cpp>")
