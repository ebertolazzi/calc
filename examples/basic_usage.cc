// Tour of the calc::Calculator API.
//
// Usage: basic_usage [input-file]   (default: road.calc in the current directory)

#include "calc.hh"

#include <cmath>
#include <iostream>

int
main( int argc, char * argv[] ) {
  calc::Calculator<double> ee;

  // variables set from C++
  ee.set( "abc", 2.5 );
  if ( auto v = ee.get( "abc" ) ) std::cout << "found abc, value = " << *v << '\n';

  // user functions: plain functions, lambdas, capturing lambdas
  ee.set_unary_fun( "power2", []( double a ) { return a * a; } );
  ee.set_binary_fun( "add", []( double a, double b ) { return a + b; } );
  double const scale{ 10 };
  ee.set_unary_fun( "scaled", [scale]( double x ) { return scale * x; } );

  // legacy interface: parse() returns true on error
  if ( !ee.parse( "power2(add(abc,1))" ) )
    std::cout << "power2(add(abc,1)) = " << ee.get_value() << '\n';

  // exception based interface
  std::cout << "scaled(sin(pi/2)) = " << ee.eval( "scaled(sin(pi/2))" ) << '\n';

  // errors
  ee.parse( "12+23/0" );
  ee.report_error( std::cout );

  try {
    (void) ee.eval( "1 + foo(2)" );
  } catch ( calc::Error const & e ) {
    std::cout << "calc::Error: " << e.what() << " (position " << e.position() << ")\n";
  }

  // parse an input file, line by line
  char const * fname{ argc > 1 ? argv[1] : "road.calc" };
  if ( ee.parse_file( fname, true ) ) std::cout << "errors while reading " << fname << '\n';

  // indexed variables: K@i with i = 2 is stored as K2
  if ( auto n = ee.get( "number_of_segments" ) ) {
    for ( int i{ 1 }; i <= static_cast<int>( *n ); ++i ) {
      ee.set( "i", i );
      std::cout << "segment " << i << ": L = " << ee.get( "L@i" ).value_or( NAN )
                << ", K = " << ee.get( "K@i" ).value_or( NAN ) << '\n';
    }
  }

  std::cout << ee << "\nbye\n";
}
