
# Vcpkg CPP Example

基于 [`vcpkg`](https://github.com/microsoft/vcpkg) 的跨平台C++样例，包含：

- 三方库依赖
- 单元测试
- 性能测试
- C++符号导出
- 持续集成



macos:
brew install pkg-config autoconf-archive automake libtool

ln -s /usr/bin/clang++ /usr/local/bin/c++
ln -s /usr/bin/clang /usr/local/bin/cc

安装xcode，然后sudo xcode-select -s /Applications/Xcode.app/Contents/Developer

cmake降级到3.xxx版本