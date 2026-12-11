executable('main',
  'main.c',
  dependencies: [
    libmpdclient_dep,
  ])

test('t_iso8601', executable('t_iso8601',
  't_iso8601.cxx',
  '../src/iso8601.c',
  include_directories: inc,
  override_options: ['cpp_std=c++17'],
  dependencies: [
    gtest_dep,
  ]),
  protocol: 'gtest')

if host_machine.system() != 'windows'
  # capture.c uses socketpair()
  test('t_commands', executable('t_commands',
    't_commands.cxx',
    'capture.c',
    include_directories: inc,
    override_options: ['cpp_std=c++17'],
    dependencies: [
      libmpdclient_dep,
      gtest_dep,
    ]),
    protocol: 'gtest')
endif

test(
  't_parser',
  executable(
    't_parser',
    't_parser.cxx',
    include_directories: inc,
    override_options: ['cpp_std=c++17'],
    dependencies: [
      libmpdclient_dep,
      gtest_dep,
    ],
  ),
  protocol: 'gtest',
)
