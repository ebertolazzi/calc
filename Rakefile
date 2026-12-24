# Rakefile — drives CMake for building, testing, documenting and installing calc.
#
#   rake                    # = rake test (configure + build + ctest, preset "debug")
#   rake build[release]     # build with another preset: debug | release | sanitize
#   rake test[sanitize]     # tests under AddressSanitizer + UBSan
#   rake check              # tests with every preset
#   rake run                # run the basic_usage example
#   rake repl               # interactive calculator
#   rake docs               # HTML documentation in docs/ (Doxygen)
#   rake install[prefix]    # install header + CMake package (default prefix: /usr/local)
#   rake clean | clobber    # remove build directories (clobber also the generated docs)
#
# Generator: Ninja if available (override with CMAKE_GENERATOR=...).

require 'rake/clean'

PRESETS        = %w[debug release sanitize].freeze
DEFAULT_PRESET = 'debug'.freeze
CMAKE          = ENV.fetch('CMAKE', 'cmake')
CTEST          = ENV.fetch('CTEST', 'ctest')

CLEAN.include('build')
CLOBBER.include('docs/*', 'docs/.nojekyll')

def preset_of(args)
  preset = (args[:preset] || DEFAULT_PRESET).to_s
  abort "unknown preset '#{preset}' (use one of: #{PRESETS.join(', ')})" unless PRESETS.include?(preset)
  preset
end

def build_dir(preset) = File.join('build', preset)

def ninja? = system('ninja --version', out: File::NULL, err: File::NULL)

def jobs = ENV.fetch('JOBS') { require 'etc'; Etc.nprocessors.to_s }

def configure(preset)
  return if File.exist?(File.join(build_dir(preset), 'CMakeCache.txt'))

  generator = ENV['CMAKE_GENERATOR'] || (ninja? ? 'Ninja' : nil)
  cmd = [CMAKE, '--preset', preset]
  cmd += ['-G', generator] if generator
  sh(*cmd)
end

desc 'Configure the build tree (preset: debug|release|sanitize)'
task :configure, [:preset] do |_, args|
  configure(preset_of(args))
end

desc 'Build library checks, tests and examples'
task :build, [:preset] do |_, args|
  preset = preset_of(args)
  configure(preset)
  sh CMAKE, '--build', '--preset', preset, '--parallel', jobs
end

desc 'Build and run the test suite with CTest'
task :test, [:preset] do |_, args|
  preset = preset_of(args)
  Rake::Task[:build].invoke(preset)
  sh CTEST, '--preset', preset, '--parallel', jobs
end

desc 'Run the tests with every preset (debug, release, sanitize)'
task :check do
  PRESETS.each do |preset|
    configure(preset)
    sh CMAKE, '--build', '--preset', preset, '--parallel', jobs
    sh CTEST, '--preset', preset
  end
end

desc 'Run the basic_usage example'
task :run, [:preset] do |_, args|
  preset = preset_of(args)
  Rake::Task[:build].invoke(preset)
  sh File.join(build_dir(preset), 'examples', 'basic_usage'), 'tests/data/road.calc'
end

desc 'Start the interactive calculator'
task :repl, [:preset] do |_, args|
  preset = preset_of(args)
  Rake::Task[:build].invoke(preset)
  sh File.join(build_dir(preset), 'examples', 'calculator')
end

desc 'Generate the HTML documentation in docs/ (requires Doxygen)'
task :docs do
  configure(DEFAULT_PRESET)
  sh CMAKE, '--build', build_dir(DEFAULT_PRESET), '--target', 'docs'
end

desc 'Open the HTML documentation'
task 'docs:open' => :docs do
  opener = RUBY_PLATFORM.include?('darwin') ? 'open' : 'xdg-open'
  sh opener, 'docs/index.html'
end

desc 'Install header and CMake package files (default prefix /usr/local)'
task :install, [:prefix] do |_, args|
  prefix = args[:prefix] || ENV.fetch('PREFIX', '/usr/local')
  Rake::Task[:build].invoke('release')
  sh CMAKE, '--install', build_dir('release'), '--prefix', prefix
end

task default: :test
