cmake_minimum_required(VERSION 3.16)
project(ZXTuneWin32Player)

# 设置C++标准
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置编译器选项
if(MSVC)
    add_compile_options(/W3 /utf-8)
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
    add_definitions(-DWIN32_LEAN_AND_MEAN)
else()
    add_compile_options(-Wall -Wextra -fpermissive)
    add_compile_options(-Wno-deprecated-declarations)
    add_compile_options(-Wno-unused-parameter)
    # z80ex opcodes_dasm.c 使用了老式的初始化方式，在新编译器下作为警告处理
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu99 -Wno-error")
endif()

# 设置包含目录
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/boost
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/3rdparty
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune
    # z80ex需要找到opcodes目录和include目录
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/3rdparty/z80ex
    ${CMAKE_CURRENT_SOURCE_DIR}/../libzxtune/3rdparty/z80ex/include
)

# 查找所有ZXTune源文件
file(GLOB_RECURSE ZXTUNE_SOURCES
    "../libzxtune/src/*.cpp"
    "../libzxtune/src/*.c"
)

# 查找3rdparty z80ex源文件（只编译主文件，opcodes通过include包含）
set(Z80EX_SOURCES
    "../libzxtune/3rdparty/z80ex/z80ex.c"
    "../libzxtune/3rdparty/z80ex/z80ex_dasm.c"
)

# 排除不需要的文件
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*test.*")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*benchmark.*")
# 只排除tools下的apps相关，保留tools/src下的error.cpp、crc.cpp等基础工具
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/tools/apps/.*\\.cpp$")
# 移除了对compress.cpp的排除，它提供了必需的Zlib函数
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/conversion/.*\\.cpp$")
# 排除需要外部库的格式支持
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/formats/packed/rar_file\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/formats/packed/lha_file\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/formats/archived/rar\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/formats/archived/lha\\.cpp$")
# 排除需要外部插件的播放器
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/core/plugins/players/xmp/.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/core/plugins/players/sid/.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/platform/src/linux/.*\\.cpp$")
# 排除所有非必需的音频后端（只保留file, wav, null和核心文件）
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/alsa_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/aylpt_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/dsound_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/flac_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/mp3_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/ogg_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/oss_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/paudio_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/sdl_.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/win32_.*\\.cpp$")
# 排除所有gates（动态加载库的桥接代码）
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/sound/backends/gates/.*\\.cpp$")

# 排除重复的插件实现（保留full版本，排除lite和stub）
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/plugins/archives/lite/.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/plugins/archives/stub/.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/plugins/containers/lite/.*\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/plugins/containers/stub/.*\\.cpp$")

# 排除重复的L10n和IO实现
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/l10n/src/boost_locale\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/l10n/src/control\\.cpp$")  # 使用stub版本
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/io/providers/network_stub\\.cpp$")

# 排除使用boost::filesystem的文件（控制台播放器不需要复杂文件系统功能）
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/io/providers/file_provider\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/io/impl/template\\.cpp$")

# 排除平台的main.cpp（使用我们自己的main.cpp）
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/platform/application/main\\.cpp$")
list(FILTER ZXTUNE_SOURCES EXCLUDE REGEX ".*/platform/src/application\\.cpp$")

# 排除z80ex示例文件
list(FILTER Z80EX_SOURCES EXCLUDE REGEX ".*/examples/.*\\.c$")

# 添加我们的源文件
set(PLAYER_SOURCES
    main.cpp
    zxtune_wrapper.cpp
    backend_stubs.cpp
    plugin_stubs.cpp
    modizer_stubs.cpp
    format_stubs.cpp
    io_stubs.cpp
)

# 创建可执行文件（包含z80ex源文件）
add_executable(zxtune_player ${PLAYER_SOURCES} ${ZXTUNE_SOURCES} ${Z80EX_SOURCES})

# 链接库（zlib必须放在最后，因为静态链接顺序）
target_link_libraries(zxtune_player
    winmm
    ole32
    oleaut32
    uuid
    advapi32
    shell32
    user32
    kernel32
    ws2_32
    /mingw64/lib/libz.a
)

# 设置输出目录
set_target_properties(zxtune_player PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 添加预处理器定义
target_compile_definitions(zxtune_player PRIVATE
    UNICODE
    _UNICODE
    BOOST_ALL_NO_LIB
    BOOST_SYSTEM_NO_DEPRECATED
    MODIZER  # 排除不支持的格式（RAR、LHA等）
    # z80ex版本定义
    Z80EX_API_REVISION=1
    Z80EX_VERSION_MAJOR=1
    Z80EX_VERSION_MINOR=19
    Z80EX_VERSION_STR="1.1.19pre1"
    Z80EX_RELEASE_TYPE="pre1"
    # 字节序定义（小端）
    WORDS_LITTLE_ENDIAN
)

# 如果是Debug模式，添加调试信息
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(zxtune_player PRIVATE _DEBUG)
else()
    target_compile_definitions(zxtune_player PRIVATE NDEBUG)
endif()
# ============================================
# 实时播放器目标
# ============================================

# 实时播放器源文件
set(REALTIME_PLAYER_SOURCES
    main_realtime.cpp
    realtime_player.cpp
    zxtune_wrapper.cpp
    backend_stubs.cpp
    plugin_stubs.cpp
    modizer_stubs.cpp
    format_stubs.cpp
    io_stubs.cpp
)

# 创建实时播放器可执行文件
add_executable(zxtune_realtime ${REALTIME_PLAYER_SOURCES} ${ZXTUNE_SOURCES} ${Z80EX_SOURCES})

# 链接库
target_link_libraries(zxtune_realtime
    winmm
    ole32
    oleaut32
    uuid
    advapi32
    shell32
    user32
    kernel32
    ws2_32
    /mingw64/lib/libz.a
)

# 设置输出目录
set_target_properties(zxtune_realtime PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 添加预处理器定义（与WAV转换器相同）
target_compile_definitions(zxtune_realtime PRIVATE
    UNICODE
    _UNICODE
    BOOST_ALL_NO_LIB
    BOOST_SYSTEM_NO_DEPRECATED
    MODIZER
    Z80EX_API_REVISION=1
    Z80EX_VERSION_MAJOR=1
    Z80EX_VERSION_MINOR=19
    Z80EX_VERSION_STR="1.1.19pre1"
    Z80EX_RELEASE_TYPE="pre1"
    WORDS_LITTLE_ENDIAN
)

# Debug/Release定义
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(zxtune_realtime PRIVATE _DEBUG)
else()
    target_compile_definitions(zxtune_realtime PRIVATE NDEBUG)
endif()

# ============================================
# 实时播放器V2目标（多音频API支持：WinMM + DirectSound）
# ============================================

# 实时播放器V2源文件
set(REALTIME_PLAYER_V2_SOURCES
    main_realtime_v2.cpp
    realtime_player_v2.cpp
    audio_driver_winmm.cpp
    audio_driver_dsound.cpp
    zxtune_wrapper.cpp
    backend_stubs.cpp
    plugin_stubs.cpp
    modizer_stubs.cpp
    format_stubs.cpp
    io_stubs.cpp
)

# 创建实时播放器V2可执行文件
add_executable(zxtune_realtime_v2 ${REALTIME_PLAYER_V2_SOURCES} ${ZXTUNE_SOURCES} ${Z80EX_SOURCES})

# 链接库（添加了DirectSound支持）
target_link_libraries(zxtune_realtime_v2
    winmm
    dsound      # DirectSound库
    dxguid      # DirectSound GUID定义
    ole32
    oleaut32
    uuid
    advapi32
    shell32
    user32
    kernel32
    ws2_32
    /mingw64/lib/libz.a
)

# 设置输出目录
set_target_properties(zxtune_realtime_v2 PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 添加预处理器定义
target_compile_definitions(zxtune_realtime_v2 PRIVATE
    UNICODE
    _UNICODE
    BOOST_ALL_NO_LIB
    BOOST_SYSTEM_NO_DEPRECATED
    MODIZER
    Z80EX_API_REVISION=1
    Z80EX_VERSION_MAJOR=1
    Z80EX_VERSION_MINOR=19
    Z80EX_VERSION_STR="1.1.19pre1"
    Z80EX_RELEASE_TYPE="pre1"
    WORDS_LITTLE_ENDIAN
)

# Debug/Release定义
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(zxtune_realtime_v2 PRIVATE _DEBUG)
else()
    target_compile_definitions(zxtune_realtime_v2 PRIVATE NDEBUG)
endif()


# ============================================
# VGM测试程序
# ============================================
set(TEST_VGM_SIMPLE_SOURCES
    test_vgm_simple.cpp
    zxtune_wrapper.cpp
    backend_stubs.cpp
    plugin_stubs.cpp
    modizer_stubs.cpp
    format_stubs.cpp
    io_stubs.cpp
)

add_executable(test_vgm_simple ${TEST_VGM_SIMPLE_SOURCES} ${ZXTUNE_SOURCES} ${Z80EX_SOURCES})

target_link_libraries(test_vgm_simple
    winmm
    dsound
    dxguid
    ole32
    oleaut32
    uuid
    advapi32
    shell32
    user32
    kernel32
    ws2_32
    /mingw64/lib/libz.a
)

set_target_properties(test_vgm_simple PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

target_compile_definitions(test_vgm_simple PRIVATE
    UNICODE
    _UNICODE
    BOOST_ALL_NO_LIB
    BOOST_SYSTEM_NO_DEPRECATED
    MODIZER
    Z80EX_API_REVISION=1
    Z80EX_VERSION_MAJOR=1
    Z80EX_VERSION_MINOR=19
    Z80EX_VERSION_STR="1.1.19pre1"
    Z80EX_RELEASE_TYPE="pre1"
    WORDS_LITTLE_ENDIAN
)

