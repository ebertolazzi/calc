// Runner of the calc test suite.
//
//   calc_suite                 run every test
//   calc_suite api language    run only the named suites
//   calc_suite --list          list suites and tests

#include "check.hh"

#include <algorithm>
#include <chrono>
#include <set>

int
main( int argc, char * argv[] ) {
  std::vector<std::string> wanted( argv + 1, argv + argc );

  if ( wanted.size() == 1 && wanted[0] == "--list" ) {
    for ( auto const & c : t::registry() ) std::cout << c.suite << '.' << c.name << '\n';
    return 0;
  }

  std::set<std::string> suites_run;
  int                   tests_run{ 0 };
  auto const            start{ std::chrono::steady_clock::now() };
  for ( auto const & c : t::registry() ) {
    if ( !wanted.empty() && std::find( wanted.begin(), wanted.end(), c.suite ) == wanted.end() ) continue;
    t::stats().current = c.suite + "." + c.name;
    try {
      c.fn();
    } catch ( std::exception const & e ) {
      t::report( false, "unexpected exception", e.what(), std::source_location::current() );
    } catch ( ... ) {
      t::report( false, "unexpected exception", "unknown type", std::source_location::current() );
    }
    suites_run.insert( c.suite );
    ++tests_run;
  }
  auto const ms{ std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now() - start ).count() };

  if ( tests_run == 0 ) {
    std::cerr << "no test matches the given suite names\n";
    return 2;
  }
  std::cout << tests_run << " tests in " << suites_run.size() << " suite(s), " << t::stats().checks << " checks, "
            << t::stats().failures << " failures (" << ms << " ms)\n";
  return t::stats().failures == 0 ? 0 : 1;
}
