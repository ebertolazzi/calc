// Unit tests for calc.hh (self-contained, no external framework).

#include "calc.hh"

#include <cmath>
#include <iostream>
#include <map>
#include <numbers>
#include <source_location>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

#ifndef CALC_TEST_DATA_DIR
#define CALC_TEST_DATA_DIR "."
#endif

namespace {

  int g_checks{ 0 };
  int g_failures{ 0 };

  void
  check( bool cond, std::string_view what, std::source_location loc = std::source_location::current() ) {
    ++g_checks;
    if ( !cond ) {
      ++g_failures;
      std::cerr << loc.file_name() << ':' << loc.line() << ": FAILED: " << what << '\n';
    }
  }

#define CHECK( ... ) check( static_cast<bool>( __VA_ARGS__ ), #__VA_ARGS__ )

  template <typename T>
  bool
  near( T a, T b, T tol = T( 1e-12 ) ) {
    return std::abs( a - b ) <= tol * ( T( 1 ) + std::abs( b ) );
  }

  using Calc = calc::Calculator<double>;
  using calc::ErrorCode;

  double
  ev( std::string_view s ) {
    Calc c;
    return c.eval( s );
  }

  ErrorCode
  err( std::string_view s ) {
    Calc c;
    c.parse( s );
    return c.error_code();
  }

  void
  test_arithmetic() {
    CHECK( ev( "1+2" ) == 3 );
    CHECK( ev( "10-2-3" ) == 5 );
    CHECK( ev( "12-(2-2)" ) == 12 );
    CHECK( ev( "2*3+4" ) == 10 );
    CHECK( ev( "2+3*4" ) == 14 );
    CHECK( ev( "8/4/2" ) == 1 );
    CHECK( ev( "(1+2)*(3+4)" ) == 21 );
    CHECK( ev( "10^4" ) == 10000 );
    CHECK( ev( "2^3^2" ) == 512 ); // right associative
    CHECK( ev( "2^-1" ) == 0.5 );
    CHECK( ev( "-2^2" ) == 4 ); // unary minus binds tighter than ^ (documented)
    CHECK( ev( "+120" ) == 120 );
    CHECK( ev( "12+-12" ) == 0 );
    CHECK( ev( "--2" ) == 2 );
    CHECK( ev( "2*-3" ) == -6 );
    CHECK( ev( " \t 1 +\t2 " ) == 3 );
  }

  void
  test_numbers() {
    CHECK( ev( ".5" ) == 0.5 );
    CHECK( ev( "1." ) == 1 );
    CHECK( ev( "1.e3" ) == 1000 );
    CHECK( ev( "2E+2" ) == 200 );
    CHECK( ev( "1e-3" ) == 0.001 );
    CHECK( ev( "0.1" ) == 0.1 ); // correctly rounded
    CHECK( err( "1e" ) == ErrorCode::InvalidNumber );
    CHECK( err( "1e+" ) == ErrorCode::InvalidNumber );
    CHECK( err( "1e999" ) == ErrorCode::InvalidNumber );
    CHECK( err( "1.2.3" ) == ErrorCode::ExpectedSeparator );
  }

  void
  test_functions_and_constants() {
    CHECK( ev( "pi" ) == std::numbers::pi );
    CHECK( ev( "e" ) == std::numbers::e );
    CHECK( near( ev( "e + sin(pi*0.5)" ), std::numbers::e + 1 ) );
    CHECK( ev( "abs(-3)" ) == 3 );
    CHECK( ev( "pos(-3)" ) == 0 && ev( "pos(3)" ) == 3 );
    CHECK( ev( "neg(-3)" ) == -3 && ev( "neg(3)" ) == 0 );
    CHECK( ev( "max(2,5)" ) == 5 && ev( "min(2,5)" ) == 2 );
    CHECK( ev( "pow(2,10)" ) == 1024 );
    CHECK( near( ev( "atan2(1,1)" ), std::numbers::pi / 4 ) );
    CHECK( ev( "sqrt(16)" ) == 4 );
    CHECK( ev( "floor(2.7)" ) == 2 && ev( "ceil(2.1)" ) == 3 );
    CHECK( near( ev( "log10(1000)" ), 3.0 ) );
    CHECK( near( ev( "log(exp(2))" ), 2.0 ) );
    CHECK( near( ev( "cbrt(27)" ), 3.0 ) );
    CHECK( ev( "hypot(3,4)" ) == 5 );
    CHECK( ev( "fmod(7,3)" ) == 1 );
    CHECK( ev( "round(2.5)" ) == 3 && ev( "trunc(-2.5)" ) == -2 );
    CHECK( ev( "max(1+1, min(3, 4))" ) == 3 );
  }

  void
  test_statements_and_variables() {
    Calc c;
    CHECK( !c.parse( "a=1+sin(3); b=1-sin(3); sqrt(a*b)" ) );
    CHECK( near( c.get_value(), std::sqrt( ( 1 + std::sin( 3.0 ) ) * ( 1 - std::sin( 3.0 ) ) ) ) );
    CHECK( c.exist( "a" ) && c.exist( "b" ) && !c.exist( "pippo" ) );

    CHECK( c.eval( "x = 1\ny = x + 1\nx + y" ) == 3 ); // newline separates expressions
    CHECK( c.eval( "u = v = 4" ) == 4 && c.get( "u" ) == 4.0 && c.get( "v" ) == 4.0 );
    CHECK( c.eval( "(w = 2) * 3" ) == 6 && c.get( "w" ) == 2.0 );
    CHECK( c.eval( "with_underscore_1 = 7" ) == 7 );
    CHECK( c.eval( ";;; 5 ;;" ) == 5 );

    bool ok{ false };
    CHECK( c.get( "w", ok ) == 2 && ok );
    CHECK( c.get( "pippo", ok ) == 0 && !ok );
    CHECK( !c.get( "pippo" ).has_value() );

    c.set( "abc", 1.0 / 3.0 );
    CHECK( c.eval( "abc*3" ) == 1 );
    CHECK( c.drop( "abc" ) && !c.exist( "abc" ) && !c.drop( "abc" ) );

    // empty input: no error, last value unchanged
    double const last{ c.get_value() };
    CHECK( !c.parse( "" ) && c.get_value() == last );
    CHECK( !c.parse( "   # only a comment" ) && c.get_value() == last );

    // evaluation stops at the first error, previous assignments are kept
    CHECK( c.parse( "p=1; q=; r=3" ) );
    CHECK( c.exist( "p" ) && !c.exist( "q" ) && !c.exist( "r" ) );
  }

  void
  test_comments() {
    CHECK( ev( "1+2 # comment ; 100" ) == 3 );
    CHECK( ev( "1 # one\n2 # two" ) == 2 );
    CHECK( ev( "# start\n42" ) == 42 );
  }

  void
  test_indexed_variables() {
    Calc c;
    CHECK( !c.parse( "i=2; K@i = 5; K@3 = 6" ) );
    CHECK( c.get( "K2" ) == 5.0 && c.get( "K3" ) == 6.0 );
    CHECK( c.eval( "K@i + K@3" ) == 11 );
    CHECK( c.get( "K@i" ) == 5.0 && c.exist( "K@i" ) );
    CHECK( c.eval( "i = 1000000; Z@i = 1" ) == 1 && c.exist( "Z1000000" ) );
    CHECK( c.eval( "j = -1; N@j = 9" ) == 9 && c.exist( "N-1" ) );

    CHECK( c.parse( "M@nope = 1" ) && c.error_code() == ErrorCode::UnknownVariable );
    CHECK( c.parse( "M@nope + 1" ) && c.error_code() == ErrorCode::UnknownVariable );
    CHECK( !c.get( "M@nope" ).has_value() );

    bool thrown{ false };
    try {
      c.set( "Q@nope", 1 );
    } catch ( calc::Error const & e ) {
      thrown = e.code() == ErrorCode::UnknownVariable && e.token() == "nope";
    }
    CHECK( thrown );
    c.set( "Q@i", 3 );
    CHECK( c.exist( "Q1000000" ) && c.drop( "Q@i" ) && !c.exist( "Q1000000" ) );
  }

  void
  test_errors() {
    CHECK( err( "1+2" ) == ErrorCode::NoError );
    CHECK( err( "1/0" ) == ErrorCode::DivideByZero );
    CHECK( err( "1 2" ) == ErrorCode::ExpectedSeparator );
    CHECK( err( "2(3)" ) == ErrorCode::ExpectedSeparator );
    CHECK( err( "2 = 3" ) == ErrorCode::ExpectedSeparator );
    CHECK( err( "(1" ) == ErrorCode::ExpectedClosePar );
    CHECK( err( "1)" ) == ErrorCode::ExpectedSeparator );
    CHECK( err( "sin 1" ) == ErrorCode::ExpectedOpenPar );
    CHECK( err( "max(1 2)" ) == ErrorCode::ExpectedComma );
    CHECK( ev( "max(1)" ) == 1 );                          // n-ary max
    CHECK( err( "sin()" ) == ErrorCode::WrongArgumentCount );
    CHECK( err( "max(1,)" ) == ErrorCode::BadPosition );
    CHECK( err( "()" ) == ErrorCode::BadPosition );
    CHECK( err( "1+" ) == ErrorCode::UnexpectedEnd );
    CHECK( err( "a=" ) == ErrorCode::UnexpectedEnd );
    CHECK( err( "1+;2" ) == ErrorCode::UnexpectedEnd );
    CHECK( err( "*2" ) == ErrorCode::BadPosition );
    CHECK( err( "1+$" ) == ErrorCode::BadPosition );
    CHECK( err( "1+\xb0" ) == ErrorCode::BadPosition ); // non-ASCII byte: no UB
    CHECK( err( "foo" ) == ErrorCode::UnknownVariable );
    CHECK( err( "foo(1)" ) == ErrorCode::UnknownVariable );
    CHECK( err( "_x" ) == ErrorCode::BadPosition );

    Calc c;
    CHECK( c.no_error() );
    CHECK( c.parse( "1 + 12/0" ) );
    CHECK( !c.no_error() );
    CHECK( c.error_position() == 6 );
    CHECK( c.error_message() == "division by zero" );

    std::ostringstream os;
    c.report_error( os );
    CHECK( os.str() == "division by zero\n\t: 1 + 12/0\n\t: ------^\n" );

    c.parse( "a = 1\nb = foo + 1\nc = 2" );
    os.str( "" );
    c.report_error( os );
    CHECK( os.str() == "unknown variable or function 'foo'\n\t: b = foo + 1\n\t: ----^\n" );

    c.parse( "1" );
    os.str( "" );
    c.report_error( os );
    CHECK( os.str() == "No error found\n" );

    // eval throws
    bool thrown{ false };
    try {
      (void) c.eval( "1 + (2" );
    } catch ( calc::Error const & e ) {
      thrown = e.code() == ErrorCode::ExpectedClosePar && e.position() == 6 &&
               std::string_view( e.what() ) == "expected ')' but found 'end of input'";
    }
    CHECK( thrown );
  }

  double
  twice( double const & a ) {
    return 2 * a;
  }

  void
  test_user_functions() {
    Calc c;
    c.set_unary_fun( "twice", twice ); // function taking const &
    c.set_unary_fun( "power2", []( double a ) { return a * a; } );
    c.set_binary_fun( "add", []( double a, double b ) { return a + b; } );
    int calls{ 0 };
    c.set_unary_fun( "count", [&calls]( double x ) { ++calls; return x; } );
    CHECK( c.eval( "power2(add(2,e))" ) == ( 2 + std::numbers::e ) * ( 2 + std::numbers::e ) );
    CHECK( c.eval( "twice(count(3))" ) == 6 && calls == 1 );
    CHECK( c.exist_unary_fun( "twice" ) && c.exist_binary_fun( "add" ) && !c.exist_unary_fun( "add" ) );

    // redefinition of a predefined function
    c.set_unary_fun( "sin", []( double ) { return 42.0; } );
    CHECK( c.eval( "sin(0)" ) == 42 );
    c.init();
    CHECK( c.eval( "sin(0)" ) == 0 );
    CHECK( c.exist_unary_fun( "twice" ) ); // init() keeps user functions

    // a throwing function is reported as FunctionError
    c.set_unary_fun( "checked_sqrt", []( double x ) {
      if ( x < 0 ) throw std::domain_error( "negative argument" );
      return std::sqrt( x );
    } );
    CHECK( c.eval( "checked_sqrt(4)" ) == 2 );
    CHECK( c.parse( "1 + checked_sqrt(-1)" ) && c.error_code() == ErrorCode::FunctionError );
    CHECK( c.error_message() == "error in function evaluation 'checked_sqrt': negative argument" );
    CHECK( c.error_position() == 4 );
  }

  void
  test_streams_and_files() {
    Calc               c;
    std::istringstream in( "a = 1\nb = a +\nc = 3 # ok\n\nd = zz\n" );
    std::ostringstream log;
    CHECK( c.parse_stream( in, true, log, "inline" ) == 2 );
    CHECK( c.get( "a" ) == 1.0 && c.get( "c" ) == 3.0 && !c.exist( "b" ) && !c.exist( "d" ) );
    CHECK( log.str().find( "in file 'inline' on line 2 found an error" ) != std::string::npos );
    CHECK( log.str().find( "on line 5" ) != std::string::npos );

    std::ostringstream log2;
    CHECK( c.parse_file( "this/file/does/not/exist.calc", true, log2 ) );
    CHECK( log2.str().find( "ERROR in opening file" ) != std::string::npos );

    Calc f;
    CHECK( !f.parse_file( CALC_TEST_DATA_DIR "/road.calc" ) );
    CHECK( f.get( "number_of_segments" ) == 4.0 );
    CHECK( f.get( "K1" ) == 0.0 && f.get( "L1" ) == 100.0 );
    CHECK( near( *f.get( "L2" ), 100 * std::numbers::pi ) && f.get( "K2" ) == 0.01 );
    CHECK( f.get( "L3" ) == 90.0 && f.get( "L4" ) == 10.0 );
    CHECK( f.get( "mesh_step_lenght" ) == 1.0 );
  }

  void
  test_review_cases() {
    // distinct index values give distinct names
    Calc c;
    CHECK( c.eval( "i=1000000000000000; j=1000000000000001; K@i=1; K@j=2; K@i" ) == 1 );
    CHECK( c.eval( "i=0.1+0.2; K@i=1; j=0.3; K@j=2; K@i" ) == 1 );
    CHECK( c.eval( "i=1.0000001; M@i=1; M@1=2; M@i" ) == 1 );
    CHECK( c.exist( "M1.0000001" ) && c.exist( "M1" ) );

    // the position of an unknown index points at the index
    CHECK( c.parse( "1 + K@nope" ) && c.error_position() == 6 );
    CHECK( c.parse( "K@nope = 1" ) && c.error_position() == 2 );

    // nesting is limited, no stack overflow
    std::string const deep( 100000, '(' );
    CHECK( c.parse( deep + "1" ) && c.error_code() == ErrorCode::NestingTooDeep );
    CHECK( c.parse( std::string( 100000, '-' ) + "1" ) && c.error_code() == ErrorCode::NestingTooDeep );
    std::string chain{ "1" };
    for ( int k{ 0 }; k < 100000; ++k ) chain += "^1";
    CHECK( c.parse( chain ) && c.error_code() == ErrorCode::NestingTooDeep );
    CHECK( c.eval( std::string( 50, '(' ) + "7" + std::string( 50, ')' ) ) == 7 );
    CHECK( !c.parse( "1" ) ); // the calculator is usable afterwards

    // re-entrant evaluation is rejected, not silently wrong
    c.set_unary_fun( "inner", [&c]( double ) { return c.eval( "1" ); } );
    CHECK( c.parse( "inner(1) + 2" ) && c.error_code() == ErrorCode::FunctionError );
    CHECK( c.eval( "3 + 4" ) == 7 ); // the guard is released

    // a function may replace itself while running
    c.set_unary_fun( "selfrep", [&c]( double x ) {
      c.set_unary_fun( "selfrep", []( double ) { return -1.0; } );
      return x;
    } );
    CHECK( c.eval( "selfrep(5)" ) == 5 && c.eval( "selfrep(5)" ) == -1 );

    // empty input to eval returns the previous value
    CHECK( c.eval( "5" ) == 5 && c.eval( "" ) == 5 && c.eval( "# comment" ) == 5 );

    // a name followed by '(' is a function call even if a variable has the same name
    CHECK( c.eval( "sin = 2; sin(0) + sin" ) == 2 );

    static_assert( !calc::Number<int> && !calc::Number<long> );
  }

  void
  test_operators_and_if() {
    CHECK( ev( "7 % 3" ) == 1 && ev( "-7 % 3" ) == -1 && ev( "7.5 % 2" ) == 1.5 );
    CHECK( err( "1 % 0" ) == ErrorCode::DivideByZero );
    CHECK( ev( "2**3**2" ) == 512 && ev( "2**-1" ) == 0.5 );
    CHECK( ev( "1 < 2" ) == 1 && ev( "2 < 1" ) == 0 && ev( "2 <= 2" ) == 1 );
    CHECK( ev( "3 > 2" ) == 1 && ev( "2 >= 3" ) == 0 );
    CHECK( ev( "2 == 2" ) == 1 && ev( "2 != 2" ) == 0 && ev( "1+1 == 2" ) == 1 );
    CHECK( ev( "1 && 0" ) == 0 && ev( "1 && 2" ) == 1 && ev( "0 || 0" ) == 0 && ev( "0 || 3" ) == 1 );
    CHECK( ev( "!0" ) == 1 && ev( "!5" ) == 0 && ev( "!!5" ) == 1 );
    CHECK( ev( "1 || 0 && 0" ) == 1 );            // && binds tighter than ||
    CHECK( ev( "1 < 2 == 1" ) == 1 );             // relation before equality
    CHECK( ev( "1 + 2 < 4" ) == 1 );              // arithmetic before relation
    CHECK( err( "1 & 2" ) == ErrorCode::ExpectedSeparator && err( "&1" ) == ErrorCode::BadPosition );

    Calc c;
    // short circuit: the right operand is not evaluated
    CHECK( c.eval( "x = 0; x != 0 && 1/x > 2" ) == 0 );
    CHECK( c.eval( "x == 0 || 1/x > 2" ) == 1 );
    CHECK( c.eval( "0 && (y = 5)" ) == 0 && !c.exist( "y" ) );

    // if: only the selected branch is evaluated
    CHECK( c.eval( "if(x == 0, 0, 1/x)" ) == 0 );
    CHECK( c.eval( "x = 4; if(x == 0, 0, 1/x)" ) == 0.25 );
    CHECK( c.eval( "if(1, 10, undefined_name)" ) == 10 );
    CHECK( c.eval( "if(0, a1 = 1, a2 = 2)" ) == 2 && !c.exist( "a1" ) && c.exist( "a2" ) );
    CHECK( c.parse( "if(1, 2)" ) && c.error_code() == ErrorCode::ExpectedComma );
    CHECK( c.parse( "if 1" ) && c.error_code() == ErrorCode::ExpectedOpenPar );
    double const Re{ 1000 };
    c.set( "Re", Re );
    CHECK( c.eval( "if(Re < 2300, 64/Re, 0.316*Re^-0.25)" ) == 64 / Re );
  }

  void
  test_nary_functions() {
    CHECK( ev( "max(3, 9, 2, 7)" ) == 9 && ev( "min(3, 9, 2, 7)" ) == 2 );
    CHECK( ev( "max(1, 2)" ) == 2 );              // still the binary one
    CHECK( ev( "sum(1, 2, 3, 4)" ) == 10 && ev( "mean(1, 2, 3, 4)" ) == 2.5 );
    CHECK( ev( "clamp(5, 0, 1)" ) == 1 && ev( "clamp(-5, 0, 1)" ) == 0 && ev( "clamp(0.5, 0, 1)" ) == 0.5 );
    CHECK( err( "clamp(1, 2)" ) == ErrorCode::WrongArgumentCount );
    CHECK( err( "clamp(1, 2, 0)" ) == ErrorCode::FunctionError );
    CHECK( err( "clamp(1, 2, 3 4)" ) == ErrorCode::ExpectedClosePar );
    CHECK( err( "sin(1, 2)" ) == ErrorCode::WrongArgumentCount );
    CHECK( err( "sin(1 2)" ) == ErrorCode::ExpectedClosePar );

    Calc c;
    c.set_nary_fun( "poly", []( std::span<double const> v ) {   // v[0] = x, coefficients follow
      double r{ 0 };
      for ( std::size_t i{ v.size() - 1 }; i > 0; --i ) r = r * v[0] + v[i];
      return r;
    }, 2 );
    CHECK( c.eval( "poly(2, 1, 0, 3)" ) == 13 );  // 1 + 0*2 + 3*2^2
    CHECK( c.exist_nary_fun( "poly" ) && c.exist_function( "poly" ) && c.exist_function( "if" ) );
    CHECK( c.parse( "poly(2)" ) && c.error_code() == ErrorCode::WrongArgumentCount );
    CHECK( c.error_message() == "wrong number of arguments for 'poly': got 1 argument(s)" );
  }

  void
  test_user_defined_in_language() {
    Calc c;
    CHECK( !c.parse( "f(x) = x^2 + 1" ) && c.exist_user_fun( "f" ) );
    CHECK( c.eval( "f(3)" ) == 10 );
    CHECK( c.eval( "g(x, y) = sqrt(x^2 + y^2); g(3, 4)" ) == 5 );
    CHECK( c.eval( "k = 2; h(x) = k*x; h(5)" ) == 10 );          // globals seen at call time
    CHECK( c.eval( "k = 3; h(5)" ) == 15 );
    CHECK( c.eval( "x = 100; f(2) + x" ) == 105 );                // parameter does not leak
    CHECK( !c.exist( "y" ) );
    CHECK( c.eval( "fact(n) = if(n <= 1, 1, n*fact(n-1)); fact(5)" ) == 120 );  // recursion
    CHECK( c.eval( "zero() = 42; zero()" ) == 42 );
    CHECK( c.eval( "f(x) = 2*x  # redefined, comment not in the body\n f(1)" ) == 2 );
    CHECK( c.user_functions().at( "f" ).body == "2*x" );

    CHECK( c.parse( "f(1, 2)" ) && c.error_code() == ErrorCode::WrongArgumentCount );
    CHECK( c.parse( "bad(x) = x +" ) && c.error_code() == ErrorCode::UnexpectedEnd && !c.exist_user_fun( "bad" ) );
    CHECK( c.parse( "dup(x, x) = x" ) && c.error_code() == ErrorCode::BadPosition );
    CHECK( c.parse( "u(x) = x / 0; 1 + u(1)" ) && c.error_code() == ErrorCode::FunctionError );
    CHECK( c.error_message() == "error in function evaluation 'u': division by zero" && c.error_position() == 18 );
    CHECK( c.parse( "inf_rec(x) = inf_rec(x); inf_rec(1)" ) && c.error_code() == ErrorCode::NestingTooDeep );
    CHECK( c.eval( "2 + 2" ) == 4 );                               // state restored after errors
    CHECK( c.drop_user_fun( "zero" ) && !c.exist_user_fun( "zero" ) );
  }

  void
  test_brackets() {
    Calc c;
    CHECK( c.eval( "i = 2; K[i] = 5; K[i+1] = 6; K[2] + K[3]" ) == 11 );
    CHECK( c.get( "K2" ) == 5.0 && c.get( "K3" ) == 6.0 && c.get( "K@i" ) == 5.0 );
    CHECK( c.eval( "A[1][2] = 7; A[1][2]" ) == 7 && c.exist( "A1_2" ) );
    CHECK( c.eval( "A[11][2] = 8; A[1][12] = 9; A[11][2]" ) == 8 );  // no ambiguity
    CHECK( c.eval( "L[K[2]] = 1; L5" ) == 1 );
    CHECK( c.parse( "K[1 = 3" ) && c.error_code() == ErrorCode::ExpectedCloseBracket );
    CHECK( c.parse( "Z[1]" ) && c.error_code() == ErrorCode::UnknownVariable && c.error_message().find( "'Z1'" ) != std::string::npos );
  }

  void
  test_constants_and_getters() {
    Calc c;
    CHECK( c.is_constant( "pi" ) && c.is_constant( "e" ) );
    CHECK( c.parse( "pi = 3" ) && c.error_code() == ErrorCode::AssignToConstant );
    CHECK( c.get( "pi" ) == std::numbers::pi );
    bool thrown{ false };
    try { c.set( "e", 1 ); } catch ( calc::Error const & err_ ) { thrown = err_.code() == ErrorCode::AssignToConstant; }
    CHECK( thrown );
    CHECK( !c.drop( "pi" ) && c.exist( "pi" ) );
    c.set_constant( "g", 9.81 );
    CHECK( c.eval( "2*g" ) == 19.62 && c.parse( "g = 1" ) );
    std::map<std::string, double> const m{ { "g", 1.0 }, { "h", 2.0 } };
    c.variables_merge( m );
    CHECK( c.get( "g" ) == 9.81 && c.get( "h" ) == 2.0 );
    CHECK( c.make_variable( "e" ) && !c.is_constant( "e" ) && c.eval( "e = 0.5" ) == 0.5 );
    c.init();
    CHECK( c.is_constant( "e" ) && c.get( "e" ) == std::numbers::e );

    CHECK( c.get_or( "nope", 3.5 ) == 3.5 && c.get_or( "g", 0 ) == 9.81 );
    CHECK( c.require( "g" ) == 9.81 );
    thrown = false;
    try { (void) c.require( "gamma" ); } catch ( calc::Error const & err_ ) {
      thrown = err_.code() == ErrorCode::UnknownVariable && err_.token() == "gamma";
    }
    CHECK( thrown );
  }

  void
  test_continuation_include_diagnostics_save() {
    Calc c;
    CHECK( c.eval( "a = 1 + \\\n 2 \\ # comment\n + 3" ) == 6 );
    CHECK( c.parse( "1 + \\ 2" ) && c.error_code() == ErrorCode::BadPosition );

    std::istringstream in( "x = 1 + \\\n    2\ny = x * \\  # comment\n  10\nz = \\\n  undefined_v\n" );
    CHECK( c.parse_stream( in, false, std::cerr, "mem" ) == 1 );
    CHECK( c.get( "x" ) == 3.0 && c.get( "y" ) == 30.0 );
    CHECK( c.diagnostics().size() == 1 );
    auto const & d{ c.diagnostics().front() };
    CHECK( d.source == "mem" && d.line == 6 && d.column == 3 && d.code == ErrorCode::UnknownVariable );
    std::ostringstream os;
    os << d;
    CHECK( os.str() == "mem:6:3: error: unknown variable or function 'undefined_v'" );

    // include, relative to the including file
    Calc f;
    std::ostringstream log;
    CHECK( f.parse_file( CALC_TEST_DATA_DIR "/include_main.calc", true, log ) );  // contains errors on purpose
    CHECK( f.get( "rho" ) == 1.2 && f.get( "nu" ) == 1.5e-5 && f.get( "Re" ) == 1.2 * 10 * 0.1 / 1.5e-5 );
    CHECK( f.get( "after_cycle" ) == 1.0 );
    std::size_t n_missing{ 0 }, n_cycle{ 0 }, n_malformed{ 0 };
    for ( auto const & dg : f.diagnostics() ) {
      CHECK( dg.code == ErrorCode::IncludeError );
      n_missing += dg.message.find( "file not found" ) != std::string::npos;
      n_cycle += dg.message.find( "recursive include" ) != std::string::npos;
      n_malformed += dg.message.find( "expected: include" ) != std::string::npos;
    }
    CHECK( f.diagnostics().size() == 3 && n_missing == 1 && n_cycle == 1 && n_malformed == 1 );
    CHECK( log.str().find( "found an error" ) != std::string::npos );

    Calc missing;
    CHECK( missing.parse_file( "no/such/file.calc" ) && missing.diagnostics().size() == 1 );

    // save and read back exactly
    Calc s;
    s.parse( "a = 0.1 + 0.2; b = -1e-300; big = 1e300; i = -1; N[i] = 4; q(x, y) = x*y + a" );
    s.set_constant( "cst", 1 );
    std::ostringstream saved;
    s.save( saved );
    CHECK( saved.str().find( "# not readable: N-1 = 4" ) != std::string::npos );
    CHECK( saved.str().find( "cst" ) == std::string::npos && saved.str().find( "pi =" ) == std::string::npos );
    Calc r;
    std::istringstream back( saved.str() );
    CHECK( r.parse_stream( back ) == 0 );
    CHECK( r.get( "a" ) == 0.1 + 0.2 && r.get( "b" ) == -1e-300 && r.get( "big" ) == 1e300 );
    CHECK( r.eval( "q(2, 3)" ) == 6 + ( 0.1 + 0.2 ) );
  }

  void
  test_value_semantics_and_maps() {
    Calc a;
    a.set( "x", 1 );
    Calc b{ a };
    b.set( "x", 2 );
    CHECK( a.get( "x" ) == 1.0 && b.get( "x" ) == 2.0 );
    Calc m{ std::move( b ) };
    CHECK( m.get( "x" ) == 2.0 );

    std::map<std::string, double> const vars{ { "u", 1.5 }, { "x", 7 } };
    a.variables_merge( vars );
    CHECK( a.get( "u" ) == 1.5 && a.get( "x" ) == 7.0 );
    std::map<std::string, double> const copy{ a.variables_map() }; // still a plain std::map
    CHECK( copy.at( "u" ) == 1.5 );

    std::ostringstream os;
    os << a;
    CHECK( os.str().find( "VARIABLES\n" ) != std::string::npos );
    CHECK( os.str().find( "u = 1.5\n" ) != std::string::npos );
    CHECK( os.str().find( "atan2, " ) != std::string::npos );
  }

  void
  test_other_types_and_legacy() {
    static_assert( calc::Number<float> && calc::Number<double> && calc::Number<long double> );
    static_assert( !calc::Number<std::string> );

    calc::Calculator<float> f;
    CHECK( f.eval( "1/3" ) == 1.0f / 3.0f );
    CHECK( f.eval( "pi" ) == std::numbers::pi_v<float> );

    calc::Calculator<long double> l;
    CHECK( l.eval( "pi" ) == std::numbers::pi_v<long double> );
    CHECK( near( l.eval( "sin(pi/6)" ), 0.5L, 1e-15L ) );

    calc_load::Calculator<double> legacy; // historical namespaces still work
    CHECK( !legacy.parse( "1+1" ) && legacy.get_value() == 2 );
    calc_defs::Calculator<> legacy2;
    CHECK( legacy2.eval( "2*2" ) == 4 );

    CHECK( calc::version == "6.0.0" );
    CHECK( calc::to_string( ErrorCode::DivideByZero ) == "division by zero" );
  }

} // namespace

int
main() {
  test_arithmetic();
  test_numbers();
  test_functions_and_constants();
  test_statements_and_variables();
  test_comments();
  test_indexed_variables();
  test_errors();
  test_user_functions();
  test_streams_and_files();
  test_review_cases();
  test_operators_and_if();
  test_nary_functions();
  test_user_defined_in_language();
  test_brackets();
  test_constants_and_getters();
  test_continuation_include_diagnostics_save();
  test_value_semantics_and_maps();
  test_other_types_and_legacy();

  std::cout << g_checks - g_failures << '/' << g_checks << " checks passed\n";
  return g_failures == 0 ? 0 : 1;
}
