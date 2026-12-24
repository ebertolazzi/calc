// Suite "functions": every predefined function, for float, double and
// long double, against <cmath>; the exact set of predefined names.

#include "check.hh"

#include <charconv>
#include <limits>
#include <numbers>
#include <set>

using calc::ErrorCode;

namespace {

  template <typename T>
  using U = T ( * )( T );
  template <typename T>
  using B = T ( * )( T, T );

  template <typename T>
  std::map<std::string, std::function<T( T )>> unary_reference() {
    std::map<std::string, std::function<T( T )>> m{
      { "abs", []( T x ) { return x > T( 0 ) ? x : T( -x ); } },
      { "pos", []( T x ) { return x > T( 0 ) ? x : T( 0 ); } },
      { "neg", []( T x ) { return x > T( 0 ) ? T( 0 ) : x; } },
      { "cos", []( T x ) { return std::cos( x ); } },     { "sin", []( T x ) { return std::sin( x ); } },
      { "tan", []( T x ) { return std::tan( x ); } },     { "acos", []( T x ) { return std::acos( x ); } },
      { "asin", []( T x ) { return std::asin( x ); } },   { "atan", []( T x ) { return std::atan( x ); } },
      { "cosh", []( T x ) { return std::cosh( x ); } },   { "sinh", []( T x ) { return std::sinh( x ); } },
      { "tanh", []( T x ) { return std::tanh( x ); } },   { "exp", []( T x ) { return std::exp( x ); } },
      { "log", []( T x ) { return std::log( x ); } },     { "log10", []( T x ) { return std::log10( x ); } },
      { "sqrt", []( T x ) { return std::sqrt( x ); } },   { "ceil", []( T x ) { return std::ceil( x ); } },
      { "floor", []( T x ) { return std::floor( x ); } }, { "acosh", []( T x ) { return std::acosh( x ); } },
      { "asinh", []( T x ) { return std::asinh( x ); } }, { "atanh", []( T x ) { return std::atanh( x ); } },
      { "cbrt", []( T x ) { return std::cbrt( x ); } },   { "exp2", []( T x ) { return std::exp2( x ); } },
      { "expm1", []( T x ) { return std::expm1( x ); } }, { "log1p", []( T x ) { return std::log1p( x ); } },
      { "log2", []( T x ) { return std::log2( x ); } },   { "round", []( T x ) { return std::round( x ); } },
      { "trunc", []( T x ) { return std::trunc( x ); } },
    };
    return m;
  }

  template <typename T>
  std::map<std::string, std::function<T( T, T )>> binary_reference() {
    return {
      { "atan2", []( T a, T b ) { return std::atan2( a, b ); } }, { "pow", []( T a, T b ) { return std::pow( a, b ); } },
      { "hypot", []( T a, T b ) { return std::hypot( a, b ); } }, { "fmod", []( T a, T b ) { return std::fmod( a, b ); } },
      { "max", []( T a, T b ) { return a > b ? a : b; } },        { "min", []( T a, T b ) { return a < b ? a : b; } },
    };
  }

  template <typename T>
  std::vector<T> samples() {
    T const inf = std::numeric_limits<T>::infinity();
    T const nan = std::numeric_limits<T>::quiet_NaN();
    return { T( 0 ), T( -0.0 ), T( 0.5 ), T( -0.5 ), T( 1 ), T( -1 ), T( 2.5 ), T( -2.5 ), T( 0.1 ),
             T( 3 ), T( -7.25 ), T( 1e-8 ), T( 100 ), T( 1e30 ), inf, -inf, nan,
             std::numeric_limits<T>::min(), std::numeric_limits<T>::denorm_min(), std::numbers::pi_v<T> };
  }

  template <typename T>
  void check_type( char const * tname ) {
    calc::Calculator<T> c;

    // exact set of names
    std::set<std::string> u, b, n;
    for ( auto const & [k, f] : c.unary_functions() ) u.insert( k );
    for ( auto const & [k, f] : c.binary_functions() ) b.insert( k );
    for ( auto const & [k, f] : c.nary_functions() ) n.insert( k );
    std::set<std::string> eu, eb;
    for ( auto const & [k, f] : unary_reference<T>() ) eu.insert( k );
    for ( auto const & [k, f] : binary_reference<T>() ) eb.insert( k );
    t::report( u == eu, tname, "unary function names differ", std::source_location::current() );
    t::report( b == eb, tname, "binary function names differ", std::source_location::current() );
    t::report( ( n == std::set<std::string>{ "clamp", "max", "mean", "min", "sum" } ), tname,
               "n-ary function names differ", std::source_location::current() );

    // every unary function on every sample, bit for bit
    for ( auto const & [name, ref] : unary_reference<T>() )
      for ( T x : samples<T>() ) {
        T const got = c.unary_functions().at( name )( x );
        T const exp = ref( x );
        t::report( t::same( got, exp ), std::string( tname ) + " " + name + "(" + t::show( x ) + ")",
                   "got " + t::show( got ) + " expected " + t::show( exp ), std::source_location::current() );
      }
    for ( auto const & [name, ref] : binary_reference<T>() )
      for ( T x : samples<T>() )
        for ( T y : { T( 0 ), T( 1 ), T( -2 ), T( 0.5 ), T( 3 ), std::numeric_limits<T>::infinity() } ) {
          T const got = c.binary_functions().at( name )( x, y );
          T const exp = ref( x, y );
          t::report( t::same( got, exp ), std::string( tname ) + " " + name + "(" + t::show( x ) + "," + t::show( y ) + ")",
                     "got " + t::show( got ) + " expected " + t::show( exp ), std::source_location::current() );
        }

    // n-ary functions
    auto const & nf = c.nary_functions();
    std::vector<T> const v{ T( 3 ), T( -1 ), T( 7.5 ), T( 2 ) };
    CHECK_SAME( nf.at( "max" ).function( v ), T( 7.5 ) );
    CHECK_SAME( nf.at( "min" ).function( v ), T( -1 ) );
    CHECK_SAME( nf.at( "sum" ).function( v ), T( 11.5 ) );
    CHECK_SAME( nf.at( "mean" ).function( v ), T( 11.5 ) / T( 4 ) );
    std::vector<T> const one{ T( 4 ) };
    CHECK_SAME( nf.at( "max" ).function( one ), T( 4 ) );
    CHECK_SAME( nf.at( "mean" ).function( one ), T( 4 ) );
    std::vector<T> const cl{ T( 5 ), T( 0 ), T( 1 ) };
    CHECK_SAME( nf.at( "clamp" ).function( cl ), T( 1 ) );
    std::vector<T> const bad{ T( 5 ), T( 1 ), T( 0 ) };
    CHECK_THROWS_AS( nf.at( "clamp" ).function( bad ), std::domain_error );
    CHECK( nf.at( "clamp" ).min_args == 3 && nf.at( "clamp" ).max_args == 3 );
    for ( char const * nm : { "max", "min", "sum", "mean" } )
      CHECK( nf.at( nm ).min_args == 1 && nf.at( nm ).max_args == calc::Calculator<T>::unlimited );

    // the constants
    CHECK_SAME( *c.get( "pi" ), std::numbers::pi_v<T> );
    CHECK_SAME( *c.get( "e" ), std::numbers::e_v<T> );
  }

  std::string lit( double v ) {
    char buf[64];
    auto r = std::to_chars( buf, buf + sizeof( buf ), v );
    return std::string( buf, r.ptr );
  }

} // namespace

TEST( functions, float_all ) { check_type<float>( "float" ); }
TEST( functions, double_all ) { check_type<double>( "double" ); }
TEST( functions, long_double_all ) { check_type<long double>( "long double" ); }

// The same values through the parser (literal -> value -> function -> result).
TEST( functions, through_the_parser ) {
  calc::Calculator<double> c;
  auto const               ur = unary_reference<double>();
  auto const               br = binary_reference<double>();
  for ( auto const & [name, ref] : ur )
    for ( double x : { 0.0, 0.5, 1.0, 2.5, 0.1, 3.0, 1e-8, 100.0, 7.25 } ) {
      for ( double s : { 1.0, -1.0 } ) {
        std::string const expr = name + "(" + ( s < 0 ? "-" : "" ) + lit( x ) + ")";
        bool const        e    = c.parse( expr );
        t::report( !e && t::same( c.get_value(), ref( s * x ) ), expr, e ? c.error_message() : t::show( c.get_value() ),
                   std::source_location::current() );
      }
    }
  for ( auto const & [name, ref] : br )
    for ( double x : { 0.5, 2.0, 3.0, -1.5 } )
      for ( double y : { 1.0, 0.25, 2.0, -4.0 } ) {
        std::string const expr = name + "(" + lit( x ) + "," + lit( y ) + ")";
        bool const        e    = c.parse( expr );
        t::report( !e && t::same( c.get_value(), ref( x, y ) ), expr, e ? c.error_message() : t::show( c.get_value() ),
                   std::source_location::current() );
      }
  CHECK_EQ( c.eval( "max(1, 5, 3)" ), 5.0 );
  CHECK_EQ( c.eval( "mean(1, 2, 3, 4)" ), 2.5 );
  CHECK_EQ( c.eval( "atan2(1, 0)" ), std::numbers::pi / 2 ); // atan2(y, x)
  CHECK( std::isnan( c.eval( "log(-1)" ) ) );                // domain errors follow <cmath>
  CHECK_EQ( c.eval( "log(0)" ), -std::numeric_limits<double>::infinity() );
  CHECK_EQ( c.eval( "fmod(5, 0) != fmod(5, 0)" ), 1.0 );     // the function: NaN, not an error
  CHECK_CODE( c, "5 % 0", ErrorCode::DivideByZero );          // the operator: error
}

TEST( functions, nan_handling_in_minmax ) {
  calc::Calculator<double> c;
  c.set( "nan", std::numeric_limits<double>::quiet_NaN() );
  // documented algorithm: max(a, b) = a > b ? a : b
  CHECK( std::isnan( c.eval( "max(1, nan)" ) ) );
  CHECK_EQ( c.eval( "max(nan, 1)" ), 1.0 );
  CHECK_EQ( c.eval( "min(nan, 1)" ), 1.0 );
  CHECK( std::isnan( c.eval( "sum(1, nan)" ) ) );
  CHECK( std::isnan( c.eval( "clamp(nan, 0, 1)" ) ) );
}
