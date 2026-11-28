project('gomoku', 'cpp', meson_version: '>=1.3.0', default_options: ['cpp_std=c++20', 'optimization=3'])

inc_dir = include_directories('inc')
ncurses = dependency('ncursesw', 'ncurses')

game_lib = static_library(
  'gokumo',
  'src/eval.cc',
  'src/game.cc',
  'src/render.cc',
  'src/search.cc',
  'src/tui.cc',
  include_directories: inc_dir,
  dependencies: ncurses,
)

game_dep = declare_dependency(link_with: game_lib, include_directories: inc_dir, dependencies: ncurses)

executable('demo', 'src/main.cc', dependencies: game_dep)
executable('train', 'src/training.cc', dependencies: game_dep)

if get_option('tests')
  gtest_main = dependency('gtest_main', required: false)
  if not gtest_main.found()
    cmake = import('cmake')
    gtest_options = cmake.subproject_options()
    gtest_options.add_cmake_defines({'BUILD_GMOCK': false, 'INSTALL_GTEST': false})
    googletest = cmake.subproject('googletest', options: gtest_options)
    gtest_main = googletest.dependency('gtest_main')
  endif

  game_tests = executable('game-tests', 'tests/game_test.cc', dependencies: [game_dep, gtest_main])
  test('game invariants', game_tests)
endif
