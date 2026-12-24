// Suite "api": every public member of calc::Calculator, calc::Error,
// calc::Diagnostic and the free functions, one by one.

#include "check.hh"

#include <cmath>
#include <map>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

using Calc = calc::Calculator<double>;
using calc::ErrorCode;

/*--------------------------------------------------------------------------*/

TEST( api, version_and_macros ) {
  CHECK_EQ( calc::version, std::string_view( "6.0.0" ) );
  CHECK_EQ( CALC_VERSION_MAJOR, 6 );
  CHECK_EQ( CALC_VERSION_MINOR, 0 );
  CHECK_EQ( CALC_VERSION_PATCH, 0 );
  CHECK_EQ( std::to_string( CALC_VERSION_MAJOR ) + "." + std::to_string( CALC_VERSION_MINOR ) + "." +
              std::to_string( CALC_VERSION_PATCH ),
            std::string( calc::version ) );
}

TEST( api, member_types ) {
  static_assert( std::is_same_v<Calc::value_type, double> );
  static_assert( std::is_same_v<Calc::pointer, double *> );
  static_assert( std::is_same_v<Calc::const_pointer, double const *> );
  static_assert( std::is_same_v<Calc::reference, double &> );
  static_assert( std::is_same_v<Calc::const_reference, double const &> );
  static_assert( std::is_same_v<Calc::unary_function, std::function<double( double )>> );
  static_assert( std::is_same_v<Calc::binary_function, std::function<double( double, double )>> );
  static_assert( std::is_same_v<Calc::nary_function, std::function<double( std::span<double const> )>> );
  static_assert( std::is_same_v<Calc::Func1, Calc::unary_function> );
  static_assert( std::is_same_v<Calc::Func2, Calc::binary_function> );
  static_assert( std::is_same_v<Calc::map_real, std::map<std::string, double>> );
  static_assert( std::is_same_v<Calc::map_real_iterator, Calc::map_real::iterator> );
  static_assert( std::is_same_v<Calc::map_real_const_iterator, Calc::map_real::const_iterator> );
  static_assert( std::is_same_v<Calc::map_fun1_iterator, Calc::map_fun1::iterator> );
  static_assert( std::is_same_v<Calc::map_fun1_const_iterator, Calc::map_fun1::const_iterator> );
  static_assert( std::is_same_v<Calc::map_fun2_iterator, Calc::map_fun2::iterator> );
  static_assert( std::is_same_v<Calc::map_fun2_const_iterator, Calc::map_fun2::const_iterator> );
  static_assert( std::is_same_v<Calc::CALCULATOR, Calc> );
  static_assert( std::is_same_v<calc::Calculator<>, Calc> );
  static_assert( Calc::max_depth == 256 );
  static_assert( Calc::max_include_depth == 32 );
  static_assert( Calc::unlimited == std::numeric_limits<std::size_t>::max() );
  CHECK( true );
}

TEST( api, value_semantics ) {
  static_assert( std::is_nothrow_move_constructible_v<Calc> || std::is_move_constructible_v<Calc> );
  static_assert( std::is_copy_constructible_v<Calc> && std::is_copy_assignable_v<Calc> );
  static_assert( std::is_move_assignable_v<Calc> && std::is_default_constructible_v<Calc> );

  Calc a;
  a.parse( "x = 1; f(t) = t + x" );
  a.set_unary_fun( "inc", []( double v ) { return v + 1; } );
  a.set_constant( "K", 2 );

  Calc b{ a }; // copy: independent state
  b.set( "x", 10 );
  b.parse( "f(t) = t * 100" );
  CHECK_EQ( a.eval( "f(1)" ), 2.0 );
  CHECK_EQ( b.eval( "f(1)" ), 100.0 );
  CHECK_EQ( b.eval( "inc(K)" ), 3.0 );
  CHECK( b.is_constant( "K" ) );

  Calc c;
  c = a; // copy assignment
  CHECK_EQ( c.eval( "f(1) + inc(0)" ), 3.0 );
  c = std::move( b ); // move assignment
  CHECK_EQ( c.eval( "x" ), 10.0 );
  Calc d{ std::move( c ) }; // move construction
  CHECK_EQ( d.eval( "f(2)" ), 200.0 );

  Calc & self = a;
  a           = self; // self assignment
  CHECK_EQ( a.eval( "f(1)" ), 2.0 );
}

TEST( api, constructor_state ) {
  Calc c;
  CHECK( c.no_error() );
  CHECK_EQ( c.error_code(), ErrorCode::NoError );
  CHECK_EQ( c.error_position(), std::size_t( 0 ) );
  CHECK_EQ( c.error_message(), std::string( "no error" ) );
  CHECK_EQ( c.get_value(), 0.0 );
  CHECK( c.diagnostics().empty() );
  CHECK_EQ( c.variables_map().size(), std::size_t( 2 ) ); // pi, e
  CHECK( c.user_functions().empty() );
  CHECK( c.is_constant( "pi" ) && c.is_constant( "e" ) );
  std::ostringstream os;
  c.report_error( os );
  CHECK_EQ( os.str(), std::string( "No error found\n" ) );
}

TEST( api, init ) {
  Calc c;
  c.set( "user_var", 3 );
  c.set_unary_fun( "sin", []( double ) { return 7.0; } );   // overrides a builtin
  c.set_binary_fun( "max", []( double, double ) { return -1.0; } );
  c.set_unary_fun( "mine", []( double x ) { return x; } );
  c.parse( "uf(x) = 2*x" );
  c.make_variable( "pi" );
  c.set( "pi", 3 );
  c.parse( "42" );
  CHECK_EQ( c.eval( "sin(0)" ), 7.0 );

  c.init();
  CHECK_EQ( c.eval( "sin(0)" ), 0.0 );          // builtin restored
  CHECK_EQ( c.eval( "max(1, 2)" ), 2.0 );
  CHECK_EQ( c.get( "pi" ), std::numbers::pi );  // constant restored
  CHECK( c.is_constant( "pi" ) );
  CHECK_EQ( c.get( "user_var" ), 3.0 );         // user state kept
  CHECK( c.exist_unary_fun( "mine" ) && c.exist_user_fun( "uf" ) );
}

/*--------------------------------------------------------------------------*/

TEST( api, parse ) {
  Calc c;
  CHECK( !c.parse( "1+2" ) );             // false on success
  CHECK_EQ( c.get_value(), 3.0 );
  CHECK( c.parse( "1+" ) );               // true on error
  CHECK( !c.no_error() );
  CHECK( !c.parse( "" ) && c.no_error() ); // error state reset
  CHECK_EQ( c.get_value(), 3.0 );         // nothing evaluated: value unchanged

  // char const *, std::string, std::string_view all accepted
  char const *      p{ "2*2" };
  std::string const s{ "3*3" };
  CHECK( !c.parse( p ) && c.get_value() == 4.0 );
  CHECK( !c.parse( s ) && c.get_value() == 9.0 );
  CHECK( !c.parse( std::string_view( "4*4;5*5" ).substr( 0, 3 ) ) && c.get_value() == 16.0 );

  // the input is copied: parsing a temporary and reporting later is safe
  c.parse( std::string( "1 + foo" ) );
  std::ostringstream os;
  c.report_error( os );
  CHECK( os.str().find( "1 + foo" ) != std::string::npos );

  // partial evaluation before an error
  CHECK( c.parse( "a1 = 7; a2 = a1 + 1; a3 = 1/0; a4 = 1" ) );
  CHECK_EQ( c.get_value(), 8.0 );
  CHECK( c.exist( "a2" ) && !c.exist( "a3" ) && !c.exist( "a4" ) );
}

TEST( api, eval ) {
  Calc c;
  CHECK_EQ( c.eval( "6*7" ), 42.0 );
  CHECK_EQ( c.get_value(), 42.0 );
  CHECK_THROWS_CODE( c.eval( "6*" ), ErrorCode::UnexpectedEnd );
  CHECK_EQ( c.get_value(), 42.0 );
  CHECK_EQ( c.eval( "" ), 42.0 );
  CHECK_EQ( c.eval( "  # comment only" ), 42.0 );
  CHECK_EQ( c.eval( "g(x) = x" ), 42.0 ); // a definition does not change the value
  CHECK_EQ( c.eval( "1; 2; 3" ), 3.0 );
  try {
    (void) c.eval( "1 + (2" );
    CHECK( false );
  } catch ( calc::Error const & e ) {
    CHECK_EQ( e.code(), ErrorCode::ExpectedClosePar );
    CHECK_EQ( e.position(), std::size_t( 6 ) );
    CHECK_EQ( e.token(), std::string( "end of input" ) );
    CHECK( e.detail().empty() );
    CHECK_EQ( std::string( e.what() ), std::string( "expected ')' but found 'end of input'" ) );
    CHECK_EQ( e.code(), c.error_code() ); // the state mirrors the exception
    CHECK_EQ( e.position(), c.error_position() );
  }
}

TEST( api, error_accessors ) {
  Calc c;
  c.parse( "x = 2 * $" );
  CHECK_EQ( c.error_code(), ErrorCode::BadPosition );
  CHECK_EQ( c.error_position(), std::size_t( 8 ) );
  CHECK_EQ( c.error_message(), std::string( "unexpected token '$'" ) );
  CHECK( !c.no_error() );
  c.parse( "1" );
  CHECK( c.no_error() && c.error_code() == ErrorCode::NoError && c.error_message() == "no error" );
}

TEST( api, report_error_format ) {
  Calc               c;
  std::ostringstream os;

  c.parse( "$" ); // error at position 0
  c.report_error( os );
  CHECK_EQ( os.str(), std::string( "unexpected token '$'\n\t: $\n\t: ^\n" ) );

  os.str( "" );
  c.parse( "1 +" ); // error at the end
  c.report_error( os );
  CHECK_EQ( os.str(), std::string( "unexpected end of expression\n\t: 1 +\n\t: ---^\n" ) );

  os.str( "" );
  c.parse( "a = 1\nb = (2\nc = 3" ); // only the offending line is shown
  c.report_error( os );
  CHECK_EQ( os.str(), std::string( "expected ')' but found 'newline'\n\t: b = (2\n\t: ------^\n" ) );

  os.str( "" );
  c.parse( "q = 1 / 0" );
  c.report_error( os );
  CHECK_EQ( os.str(), std::string( "division by zero\n\t: q = 1 / 0\n\t: ------^\n" ) );
}

/*--------------------------------------------------------------------------*/

TEST( api, set_and_get ) {
  Calc c;
  c.set( "a", 1.5 );
  c.set( std::string( "b" ), -2 );
  c.set( std::string_view( "cc" ), 0.0 );
  CHECK_EQ( c.get( "a" ), 1.5 );
  CHECK_EQ( c.get( "b" ), -2.0 );
  CHECK_EQ( c.get( "cc" ), 0.0 );
  c.set( "a", 2.5 ); // overwrite
  CHECK_EQ( c.get( "a" ), 2.5 );

  bool   ok{ false };
  double v{ c.get( "a", ok ) };
  CHECK( ok && v == 2.5 );
  v = c.get( "missing", ok );
  CHECK( !ok && v == 0.0 );
  ok = true;
  v  = c.get( "M@missing", ok ); // unknown index: not an exception
  CHECK( !ok && v == 0.0 );

  CHECK( !c.get( "missing" ).has_value() );
  CHECK( !c.get( "" ).has_value() );
  std::optional<double> const o{ c.get( "pi" ) };
  CHECK( o.has_value() && *o == std::numbers::pi );

  // indexed names
  c.set( "i", 3 );
  c.set( "K@i", 30 );
  c.set( "K@4", 40 );
  CHECK_EQ( c.get( "K3" ), 30.0 );
  CHECK_EQ( c.get( "K@i" ), 30.0 );
  CHECK_EQ( c.get( "K@4" ), 40.0 );
  CHECK_THROWS_CODE( c.set( "K@nope", 1 ), ErrorCode::UnknownVariable );
  try {
    c.set( "K@nope", 1 );
  } catch ( calc::Error const & e ) {
    CHECK_EQ( e.token(), std::string( "nope" ) );
    CHECK_EQ( e.position(), std::size_t( 2 ) );
  }
  CHECK_THROWS_CODE( c.set( "pi", 3 ), ErrorCode::AssignToConstant );
}

TEST( api, get_or_and_require ) {
  Calc c;
  c.set( "g", 9.81 );
  CHECK_EQ( c.get_or( "g", 0 ), 9.81 );
  CHECK_EQ( c.get_or( "h", -1 ), -1.0 );
  CHECK_EQ( c.get_or( "K@nope", 5 ), 5.0 );
  CHECK_EQ( c.require( "g" ), 9.81 );
  CHECK_EQ( c.require( "pi" ), std::numbers::pi );
  CHECK_THROWS_CODE( c.require( "h" ), ErrorCode::UnknownVariable );
  try {
    (void) c.require( "rho" );
  } catch ( calc::Error const & e ) {
    CHECK_EQ( e.token(), std::string( "rho" ) );
    CHECK_EQ( e.detail(), std::string( "required variable is not defined" ) );
    CHECK_EQ( std::string( e.what() ),
              std::string( "unknown variable or function 'rho': required variable is not defined" ) );
  }
}

TEST( api, exist_and_drop ) {
  Calc c;
  CHECK( c.exist( "pi" ) && c.exist( "e" ) && !c.exist( "x" ) );
  c.set( "x", 1 );
  CHECK( c.exist( "x" ) );
  CHECK( c.drop( "x" ) );
  CHECK( !c.exist( "x" ) );
  CHECK( !c.drop( "x" ) );           // already gone
  CHECK( !c.drop( "never" ) );
  CHECK( !c.drop( "pi" ) && c.exist( "pi" ) ); // constants are not dropped
  c.set( "j", 2 );
  c.set( "Z@j", 1 );
  CHECK( c.exist( "Z@j" ) && c.exist( "Z2" ) );
  CHECK( c.drop( "Z@j" ) && !c.exist( "Z2" ) );
  CHECK( !c.exist( "Z@undefined" ) && !c.drop( "Z@undefined" ) );
}

TEST( api, constants ) {
  Calc c;
  CHECK( c.is_constant( "pi" ) && c.is_constant( "e" ) && !c.is_constant( "x" ) );
  c.set_constant( "g", 9.81 );
  CHECK( c.is_constant( "g" ) && c.get( "g" ) == 9.81 );
  c.set_constant( "g", 9.80665 ); // redefinition through set_constant is allowed
  CHECK_EQ( c.get( "g" ), 9.80665 );
  CHECK_CODE( c, "g = 1", ErrorCode::AssignToConstant );
  CHECK_CODE( c, "e = 1", ErrorCode::AssignToConstant );
  CHECK_CODE( c, "x = g = 1", ErrorCode::AssignToConstant );
  CHECK( !c.exist( "x" ) );       // the error happens before x is assigned
  CHECK_THROWS_CODE( c.set( "g", 1 ), ErrorCode::AssignToConstant );

  CHECK( c.make_variable( "g" ) );
  CHECK( !c.make_variable( "g" ) ); // no longer a constant
  CHECK( !c.make_variable( "undefined_name" ) );
  CHECK_EQ( c.eval( "g = 1" ), 1.0 );
  CHECK( c.drop( "g" ) );

  // constant by indexed name
  c.set( "i", 1 );
  c.set_constant( "C1", 5 );
  CHECK_CODE( c, "C@i = 2", ErrorCode::AssignToConstant );
  CHECK_CODE( c, "C[1] = 2", ErrorCode::AssignToConstant );
  CHECK_EQ( c.get( "C1" ), 5.0 );
}

TEST( api, variables_map_and_merge ) {
  Calc a;
  a.parse( "x = 1; y = 2" );
  auto const & m{ a.variables_map() };
  CHECK_EQ( m.size(), std::size_t( 4 ) );
  CHECK_EQ( m.at( "x" ), 1.0 );
  std::map<std::string, double> const plain{ a.variables_map() }; // convertible to a plain map
  CHECK_EQ( plain.at( "y" ), 2.0 );

  Calc b;
  b.set( "y", 100 );
  b.variables_merge( a.variables_map() );
  CHECK_EQ( b.get( "x" ), 1.0 );
  CHECK_EQ( b.get( "y" ), 2.0 ); // overwritten
  CHECK_EQ( b.get( "pi" ), std::numbers::pi );

  // any range of pairs, any convertible types; constants untouched
  std::vector<std::pair<std::string_view, int>> const v{ { "n", 3 }, { "pi", 4 } };
  b.variables_merge( v );
  CHECK_EQ( b.get( "n" ), 3.0 );
  CHECK_EQ( b.get( "pi" ), std::numbers::pi );
  std::unordered_map<std::string, float> const u{ { "f", 0.5f } };
  b.variables_merge( u );
  CHECK_EQ( b.get( "f" ), 0.5 );
}

/*--------------------------------------------------------------------------*/

namespace {
  double plain_unary( double x ) { return x + 0.5; }
  double plain_cref( double const & x ) { return 2 * x; }
  double plain_binary( double a, double b ) { return a - b; }
  struct Functor {
    double k;
    double operator()( double x ) const { return k * x; }
  };
} // namespace

TEST( api, set_unary_fun ) {
  Calc c;
  c.set_unary_fun( "p", plain_unary );
  c.set_unary_fun( "q", &plain_cref );
  c.set_unary_fun( std::string( "r" ), Functor{ 3 } );
  c.set_unary_fun( std::string_view( "s" ), []( double x ) { return -x; } );
  int calls{ 0 };
  c.set_unary_fun( "counted", [&calls]( double x ) mutable { ++calls; return x; } );
  c.set_unary_fun( "to_float", []( double x ) -> float { return static_cast<float>( x ); } ); // convertible result
  CHECK_EQ( c.eval( "p(1)" ), 1.5 );
  CHECK_EQ( c.eval( "q(1)" ), 2.0 );
  CHECK_EQ( c.eval( "r(2)" ), 6.0 );
  CHECK_EQ( c.eval( "s(2)" ), -2.0 );
  CHECK_EQ( c.eval( "counted(1) + counted(2)" ), 3.0 );
  CHECK_EQ( calls, 2 );
  CHECK_EQ( c.eval( "to_float(0.1)" ), static_cast<double>( 0.1f ) );
  CHECK( c.exist_unary_fun( "p" ) && !c.exist_binary_fun( "p" ) );
  c.set_unary_fun( "p", []( double ) { return 0.0; } ); // replace
  CHECK_EQ( c.eval( "p(1)" ), 0.0 );
  CHECK_EQ( c.unary_functions().at( "r" )( 4 ), 12.0 );
}

TEST( api, set_binary_fun ) {
  Calc c;
  c.set_binary_fun( "sub", plain_binary );
  c.set_binary_fun( "avg2", []( double a, double b ) { return ( a + b ) / 2; } );
  CHECK_EQ( c.eval( "sub(5, 3)" ), 2.0 );
  CHECK_EQ( c.eval( "avg2(1, 2)" ), 1.5 );
  CHECK( c.exist_binary_fun( "sub" ) && !c.exist_unary_fun( "sub" ) );
  CHECK_EQ( c.binary_functions().at( "sub" )( 1, 1 ), 0.0 );
  CHECK_CODE( c, "sub(1)", ErrorCode::WrongArgumentCount );
  // the same name may have a unary and a binary version
  c.set_unary_fun( "sub", []( double x ) { return -x; } );
  CHECK_EQ( c.eval( "sub(5)" ), -5.0 );
  CHECK_EQ( c.eval( "sub(5, 1)" ), 4.0 );
}

TEST( api, set_nary_fun ) {
  Calc c;
  c.set_nary_fun( "count", []( std::span<double const> v ) { return static_cast<double>( v.size() ); } );
  c.set_nary_fun( "two_or_three", []( std::span<double const> v ) { return v.back(); }, 2, 3 );
  c.set_nary_fun( "zero_ok", []( std::span<double const> v ) { return static_cast<double>( v.size() ); }, 0, 0 );
  CHECK_EQ( c.eval( "count(1)" ), 1.0 );
  CHECK_EQ( c.eval( "count(1,2,3,4,5,6,7,8,9,10)" ), 10.0 );
  CHECK_CODE( c, "count()", ErrorCode::WrongArgumentCount ); // default min is 1
  CHECK_EQ( c.eval( "two_or_three(1, 2)" ), 2.0 );
  CHECK_EQ( c.eval( "two_or_three(1, 2, 3)" ), 3.0 );
  CHECK_CODE( c, "two_or_three(1)", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "two_or_three(1, 2, 3, 4)", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "two_or_three(1, 2, 3 4)", ErrorCode::ExpectedClosePar );
  CHECK_CODE( c, "two_or_three(1 2)", ErrorCode::ExpectedComma );
  CHECK_EQ( c.eval( "zero_ok()" ), 0.0 );
  CHECK( c.exist_nary_fun( "count" ) );
  auto const & nf{ c.nary_functions().at( "two_or_three" ) };
  CHECK( nf.min_args == 2 && nf.max_args == 3 );
  std::vector<double> const args{ 4, 5 };
  CHECK_EQ( nf.function( args ), 5.0 );
  CHECK_EQ( c.nary_functions().at( "count" ).max_args, Calc::unlimited );
}

TEST( api, exist_function_family ) {
  Calc c;
  c.parse( "lang(x) = x" );
  CHECK( c.exist_function( "sin" ) && c.exist_function( "atan2" ) && c.exist_function( "sum" ) );
  CHECK( c.exist_function( "lang" ) && c.exist_function( "if" ) );
  CHECK( !c.exist_function( "nothing" ) && !c.exist_function( "pi" ) );
  CHECK( c.exist_unary_fun( "sin" ) && !c.exist_unary_fun( "atan2" ) );
  CHECK( c.exist_binary_fun( "atan2" ) && c.exist_binary_fun( "max" ) );
  CHECK( c.exist_nary_fun( "max" ) && c.exist_nary_fun( "clamp" ) && !c.exist_nary_fun( "sin" ) );
  CHECK( c.exist_user_fun( "lang" ) && !c.exist_user_fun( "sin" ) );
}

TEST( api, user_functions_access_and_drop ) {
  Calc c;
  c.parse( "f(x, y) = x*y + 1   # comment" );
  c.parse( "k() = 5" );
  auto const & u{ c.user_functions() };
  CHECK_EQ( u.size(), std::size_t( 2 ) );
  CHECK( ( u.at( "f" ).params == std::vector<std::string>{ "x", "y" } ) );
  CHECK_EQ( u.at( "f" ).body, std::string( "x*y + 1" ) );
  CHECK( u.at( "k" ).params.empty() && u.at( "k" ).body == "5" );
  CHECK( c.drop_user_fun( "k" ) && !c.exist_user_fun( "k" ) );
  CHECK( !c.drop_user_fun( "k" ) );
  CHECK( !c.drop_user_fun( "sin" ) ); // only language functions
  CHECK( c.exist_unary_fun( "sin" ) );
}

/*--------------------------------------------------------------------------*/

TEST( api, print_and_stream_operator ) {
  Calc c;
  std::ostringstream expected;
  expected << "\nUNARY FUNCTIONS\n";
  for ( auto const & [n, f] : c.unary_functions() ) expected << n << ", ";
  expected << "\n\nBINARY FUNCTIONS\n";
  for ( auto const & [n, f] : c.binary_functions() ) expected << n << ", ";
  expected << "\n\nN-ARY FUNCTIONS\n";
  for ( auto const & [n, f] : c.nary_functions() ) expected << n << ", ";
  expected << "\n\nVARIABLES\ne = 2.71828  (constant)\npi = 3.14159  (constant)\nEND LIST\n";

  std::ostringstream p, s;
  c.print( p );
  s << c;
  CHECK_EQ( p.str(), expected.str() );
  CHECK_EQ( s.str(), p.str() );

  c.parse( "f(a, b) = a+b; x = 2" );
  std::ostringstream q;
  q << c;
  CHECK( q.str().find( "\n\nUSER FUNCTIONS\nf(a, b) = a+b\n" ) != std::string::npos );
  CHECK( q.str().find( "\nx = 2\n" ) != std::string::npos );
  CHECK( q.str().ends_with( "END LIST\n" ) );
}

TEST( api, save_to_stream_and_file ) {
  Calc c;
  c.parse( "a = 1/3; b = -0.0; c1 = 1e-300; f(x) = x^2 + a" );
  std::ostringstream os;
  c.save( os );
  std::string const text{ os.str() };
  CHECK( text.starts_with( "# variables and functions saved by calc 6.0.0\n" ) );
  CHECK( text.find( "a = 0.3333333333333333\n" ) != std::string::npos );
  CHECK( text.find( "b = -0\n" ) != std::string::npos );
  CHECK( text.find( "f(x) = x^2 + a\n" ) != std::string::npos );
  CHECK( text.find( "pi" ) == std::string::npos );

  Calc               r;
  std::istringstream in( text );
  CHECK_EQ( r.parse_stream( in ), std::size_t( 0 ) );
  CHECK_SAME( *r.get( "a" ), 1.0 / 3.0 );
  CHECK_SAME( *r.get( "b" ), -0.0 );
  CHECK_SAME( *r.get( "c1" ), 1e-300 );
  CHECK_EQ( r.eval( "f(2)" ), 4 + 1.0 / 3.0 );

  std::filesystem::path const dir{ CALC_TEST_TMP_DIR };
  std::filesystem::create_directories( dir );
  auto const file{ dir / "api_save.calc" };
  CHECK( c.save( file ) );
  Calc rf;
  CHECK( !rf.parse_file( file ) );
  CHECK_SAME( *rf.get( "a" ), 1.0 / 3.0 );
  CHECK( !c.save( dir / "no_such_dir" / "x.calc" ) );
}

TEST( api, parse_stream_and_file_return_values ) {
  Calc               c;
  std::istringstream ok( "a = 1\nb = 2\n" );
  CHECK_EQ( c.parse_stream( ok ), std::size_t( 0 ) );
  std::istringstream bad( "a = \n b = 2\n c = $\n" );
  CHECK_EQ( c.parse_stream( bad ), std::size_t( 2 ) );
  CHECK_EQ( c.diagnostics().size(), std::size_t( 2 ) );
  std::istringstream empty( "" );
  CHECK_EQ( c.parse_stream( empty ), std::size_t( 0 ) );
  CHECK( c.diagnostics().empty() ); // cleared at each call

  CHECK( !c.parse_file( CALC_TEST_DATA_DIR "/road.calc" ) );
  CHECK( c.diagnostics().empty() );
  CHECK( c.parse_file( CALC_TEST_DATA_DIR "/does_not_exist.calc" ) );
  CHECK_EQ( c.diagnostics().size(), std::size_t( 1 ) );
  CHECK_EQ( c.diagnostics()[0].code, ErrorCode::IncludeError );
  CHECK_EQ( c.diagnostics()[0].line, std::size_t( 0 ) );

  std::string const     as_string{ CALC_TEST_DATA_DIR "/road.calc" };
  std::filesystem::path as_path{ as_string };
  CHECK( !c.parse_file( as_string ) && !c.parse_file( as_path ) && !c.parse_file( as_string.c_str() ) );

  std::ostringstream log;
  c.parse_file( CALC_TEST_DATA_DIR "/does_not_exist.calc", true, log );
  CHECK_EQ( log.str(), "ERROR in opening file '" CALC_TEST_DATA_DIR "/does_not_exist.calc'\n" );
}

/*--------------------------------------------------------------------------*/

TEST( api, error_class ) {
  calc::Error const e( ErrorCode::FunctionError, "f", 7, "boom" );
  static_assert( std::is_base_of_v<std::runtime_error, calc::Error> );
  CHECK_EQ( e.code(), ErrorCode::FunctionError );
  CHECK_EQ( e.token(), std::string( "f" ) );
  CHECK_EQ( e.position(), std::size_t( 7 ) );
  CHECK_EQ( e.detail(), std::string( "boom" ) );
  CHECK_EQ( std::string( e.what() ), std::string( "error in function evaluation 'f': boom" ) );
  calc::Error const copy{ e };
  CHECK_EQ( std::string( copy.what() ), std::string( e.what() ) );
  calc::Error const no_detail( ErrorCode::DivideByZero, "/", 0 );
  CHECK_EQ( std::string( no_detail.what() ), std::string( "division by zero" ) );
}

TEST( api, to_string_every_code ) {
  std::vector<std::pair<ErrorCode, std::string_view>> const all{
    { ErrorCode::NoError, "no error" },
    { ErrorCode::DivideByZero, "division by zero" },
    { ErrorCode::ExpectedOpenPar, "expected '('" },
    { ErrorCode::ExpectedClosePar, "expected ')'" },
    { ErrorCode::ExpectedComma, "expected ','" },
    { ErrorCode::ExpectedCloseBracket, "expected ']'" },
    { ErrorCode::UnknownVariable, "unknown variable or function" },
    { ErrorCode::BadPosition, "unexpected token" },
    { ErrorCode::UnexpectedEnd, "unexpected end of expression" },
    { ErrorCode::ExpectedSeparator, "expected ';', newline or end of input" },
    { ErrorCode::InvalidNumber, "invalid number" },
    { ErrorCode::NestingTooDeep, "expression nested too deeply" },
    { ErrorCode::WrongArgumentCount, "wrong number of arguments for" },
    { ErrorCode::AssignToConstant, "cannot assign to constant" },
    { ErrorCode::IncludeError, "cannot include" },
    { ErrorCode::FunctionError, "error in function evaluation" },
    { ErrorCode::UnknownError, "unknown error" },
  };
  for ( auto const & [code, text] : all ) CHECK_EQ( calc::to_string( code ), text );
  static_assert( calc::to_string( ErrorCode::NoError ) == "no error" ); // constexpr
  CHECK_EQ( calc::to_string( static_cast<ErrorCode>( 999 ) ), std::string_view( "unknown error" ) );
}

TEST( api, diagnostic_printing ) {
  calc::Diagnostic const d{ "in.calc", 3, 7, ErrorCode::BadPosition, "unexpected token '$'" };
  std::ostringstream     os;
  os << d;
  CHECK_EQ( os.str(), std::string( "in.calc:3:7: error: unexpected token '$'" ) );
  calc::Diagnostic const n{ "missing.calc", 0, 0, ErrorCode::IncludeError, "cannot include" };
  std::ostringstream     os2;
  os2 << n;
  CHECK_EQ( os2.str(), std::string( "missing.calc: error: cannot include" ) );
}

/*--------------------------------------------------------------------------*/

TEST( api, callbacks_and_reentrancy ) {
  Calc c;
  // a callback may change variables and functions of the same calculator
  c.set_unary_fun( "store", [&c]( double x ) { c.set( "stored", x ); return x; } );
  CHECK_EQ( c.eval( "store(4) + stored" ), 8.0 );
  c.set_unary_fun( "define", [&c]( double x ) { c.set_unary_fun( "made", []( double y ) { return y * 2; } ); return x; } );
  CHECK_EQ( c.eval( "define(1) + made(3)" ), 7.0 );

  // but must not evaluate with it: logic_error, reported as FunctionError
  c.set_unary_fun( "nested_eval", [&c]( double ) { return c.eval( "1" ); } );
  c.set_unary_fun( "nested_parse", [&c]( double ) { return c.parse( "1" ) ? 1.0 : 0.0; } );
  c.set_nary_fun( "nested_file", [&c]( std::span<double const> ) { return c.parse_file( "x" ) ? 1.0 : 0.0; } );
  CHECK_CODE( c, "nested_eval(1)", ErrorCode::FunctionError );
  CHECK( c.error_message().find( "nested_eval" ) != std::string::npos );
  CHECK_CODE( c, "nested_parse(1)", ErrorCode::FunctionError );
  CHECK_CODE( c, "nested_file(1)", ErrorCode::FunctionError );
  CHECK_EQ( c.eval( "1 + 1" ), 2.0 ); // guard released

  // a second calculator can be used inside a callback
  Calc other;
  c.set_unary_fun( "via_other", [&other]( double x ) { other.set( "x", x ); return other.eval( "x*10" ); } );
  CHECK_EQ( c.eval( "via_other(2)" ), 20.0 );
}

TEST( api, exceptions_from_callbacks ) {
  Calc c;
  c.set_unary_fun( "throw_std", []( double ) -> double { throw std::runtime_error( "std failure" ); } );
  c.set_unary_fun( "throw_calc", []( double ) -> double { throw calc::Error( ErrorCode::DivideByZero, "inner", 0 ); } );
  c.set_unary_fun( "throw_int", []( double ) -> double { throw 42; } );
  CHECK_CODE( c, "1 + throw_std(1)", ErrorCode::FunctionError );
  CHECK_EQ( c.error_message(), std::string( "error in function evaluation 'throw_std': std failure" ) );
  CHECK_EQ( c.error_position(), std::size_t( 4 ) );
  CHECK_CODE( c, "throw_calc(1)", ErrorCode::DivideByZero ); // calc::Error passes through
  CHECK_CODE( c, "throw_int(1)", ErrorCode::UnknownError );  // anything else
  CHECK_EQ( c.eval( "2" ), 2.0 );
}

TEST( api, independent_instances_in_threads ) {
  std::vector<double> results( 4, 0.0 );
  std::vector<std::thread> threads;
  for ( std::size_t k{ 0 }; k < results.size(); ++k ) {
    threads.emplace_back( [k, &results] {
      Calc c;
      c.set( "k", static_cast<double>( k ) );
      double acc{ 0 };
      for ( int i{ 0 }; i < 2000; ++i ) {
        c.set( "i", i );
        acc += c.eval( "k*i % 7 + sum(1, 2, 3)" );
      }
      results[k] = acc;
    } );
  }
  for ( auto & th : threads ) th.join();
  for ( std::size_t k{ 0 }; k < results.size(); ++k ) {
    double expected{ 0 };
    for ( int i{ 0 }; i < 2000; ++i ) expected += std::fmod( static_cast<double>( k ) * i, 7.0 ) + 6;
    CHECK_EQ( results[k], expected );
  }
}

TEST( api, legacy_namespaces ) {
  calc_load::Calculator<double> a;
  calc_defs::Calculator<double> b;
  static_assert( std::is_same_v<calc_load::Calculator<double>, calc::Calculator<double>> );
  static_assert( std::is_same_v<calc_defs::Calculator<>, calc::Calculator<double>> );
  CHECK( !a.parse( "1+1" ) && a.get_value() == 2 );
  CHECK_EQ( b.eval( "2*3" ), 6.0 );
}

/*--------------------------------------------------------------------------*/

TEST( api, init_restores_predefined_over_language_functions ) {
  Calc c;
  c.parse( "sin(x) = 2*x; atan2(a, b) = 0; max(a, b) = 0; mine(x) = x" );
  c.init();
  CHECK_EQ( c.eval( "sin(1)" ), std::sin( 1.0 ) );
  CHECK_EQ( c.eval( "atan2(1, 1)" ), std::atan2( 1.0, 1.0 ) );
  CHECK_EQ( c.eval( "max(1, 2)" ), 2.0 );
  CHECK( !c.exist_user_fun( "sin" ) && !c.exist_user_fun( "atan2" ) && !c.exist_user_fun( "max" ) );
  CHECK( c.exist_user_fun( "mine" ) ); // other language functions are kept
}

TEST( api, callback_errors_reported_at_the_call ) {
  Calc c;
  c.set_unary_fun( "g", [&c]( double x ) { return x * c.require( "k" ); } );
  CHECK_CODE( c, "y = 1 + g(2)", ErrorCode::UnknownVariable );
  CHECK_EQ( c.error_position(), std::size_t( 8 ) );
  c.set_unary_fun( "setpi", [&c]( double x ) { c.set( "pi", x ); return x; } );
  CHECK_CODE( c, "1 + setpi(2)", ErrorCode::AssignToConstant );
  CHECK_EQ( c.error_position(), std::size_t( 4 ) );
}

TEST( api, copy_made_during_evaluation_is_usable ) {
  Calc                  c;
  std::unique_ptr<Calc> snap;
  c.set( "v", 3 );
  c.set_unary_fun( "snapshot", [&]( double x ) { snap = std::make_unique<Calc>( c ); return x; } );
  CHECK_EQ( c.eval( "snapshot(1)" ), 1.0 );
  CHECK( snap != nullptr );
  CHECK_EQ( snap->eval( "v * 2" ), 6.0 ); // the copy is not marked busy
  Calc assigned;
  c.set_unary_fun( "assign", [&]( double x ) { assigned = c; return x; } );
  CHECK_EQ( c.eval( "assign(1)" ), 1.0 );
  CHECK_EQ( assigned.eval( "v + 1" ), 4.0 );
}
