test(
  'TestInternal',
  executable(
    'TestInternal',
    't_iso8601.cxx',
    '../src/iso8601.c',
    include_directories: inc,
    override_options: ['cpp_std=c++17'],
    dependencies: [
      gtest_dep,
    ],
  ),
  protocol: 'gtest',
)

test(
  'TestLibmpdclient',
  executable(
    'TestLibmpdclient',
    't_commands.cxx',
    't_names.cxx',
    't_parser.cxx',
    't_settings.cxx',
    'capture.c',
    include_directories: inc,
    override_options: ['cpp_std=c++17'],
    dependencies: [
      libmpdclient_dep,
      platform_deps,
      gtest_dep,
    ],
  ),
  protocol: 'gtest',
)
