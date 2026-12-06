# LuauBridge

The Luau bridge for NEET Computers. This includes the bridge and the build system.

### Building for the mod

Run `./build.sh` to run the build system. This has to be done on a glibc linux distro.

For the script to successfully run, you need to add platform-specific JVMs in the `jdks` folder. The current builds use OpenJDK 11 from Azul

The JDK roots / Java home folders need to be placed in folders corresponding to platform and architecture. The following platforms and architectures are currently used:

- `win32_x64`
- `linux_x64`
- `linux_aarch64`

More platform support will be added in the future.

The following dependencies need to be installed to build for all of the platforms. The following Debian package names correspond to the required dependencies.

- `build-essential`
- `cmake`
- `mingw-w64`
- `g++-mingw-w64-ucrt64`
- `gcc-mingw-w64-ucrt64`
- `gcc-aarch64-linux-gnu` 
- `g++-aarch64-linux-gnu`
- `cpp-aarch64-linux-gnu`
