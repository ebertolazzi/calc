// Suite "errors": every ErrorCode, with its exact message, token and
// position, the report_error() layout, and recovery after each error.

#include "check.hh"

#include <set>

using Calc = calc::Calculator<double>;
using calc::ErrorCode;

namespace {
  struct ErrCase {
    char const * input;
    ErrorCode    code;
    std::size_t  position;
    char const * message;
  };

  ErrCase const cases[] = {
    { "1/0", ErrorCode::DivideByZero, 1, "division by zero" },
    { "5 % 0", ErrorCode::DivideByZero, 2, "division by zero" },
    { "x = 1 + 2/(1-1)", ErrorCode::DivideByZero, 9, "division by zero" },
    { "sin 1", ErrorCode::ExpectedOpenPar, 4, "expected '(' but found '1'" },
    { "(1+2", ErrorCode::ExpectedClosePar, 4, "expected ')' but found 'end of input'" },
    { "(1+2;", ErrorCode::ExpectedClosePar, 4, "expected ')' but found ';'" },
    { "(1+2\n)", ErrorCode::ExpectedClosePar, 4, "expected ')' but found 'newline'" },
    { "sin(1 2)", ErrorCode::ExpectedClosePar, 6, "expected ')' but found '2'" },
    { "max(1 2)", ErrorCode::ExpectedComma, 6, "expected ',' but found '2'" },
    { "if(1 2, 3)", ErrorCode::ExpectedComma, 5, "expected ',' but found '2'" },
    { "K[1", ErrorCode::ExpectedCloseBracket, 3, "expected ']' but found 'end of input'" },
    { "foo + 1", ErrorCode::UnknownVariable, 0, "unknown variable or function 'foo'" },
    { "1 + foo(2)", ErrorCode::UnknownVariable, 4, "unknown variable or function 'foo'" },
    { "K@j", ErrorCode::UnknownVariable, 2, "unknown variable or function 'j'" },
    { "2 * )", ErrorCode::BadPosition, 4, "unexpected token ')'" },
    { "1 + $", ErrorCode::BadPosition, 4, "unexpected token '$'" },
    { "&& 1", ErrorCode::BadPosition, 0, "unexpected token '&&'" },
    { "1 +", ErrorCode::UnexpectedEnd, 3, "unexpected end of expression" },
    { "1 + ;", ErrorCode::UnexpectedEnd, 4, "unexpected end of expression" },
    { "1 2", ErrorCode::ExpectedSeparator, 2, "expected ';', newline or end of input but found '2'" },
    { "a = 1 b = 2", ErrorCode::ExpectedSeparator, 6, "expected ';', newline or end of input but found 'b'" },
    { "1e+", ErrorCode::InvalidNumber, 0, "invalid number '1e+'" },
    { "2 * 1e999", ErrorCode::InvalidNumber, 4, "invalid number '1e999'" },
    { "sin(1, 2)", ErrorCode::WrongArgumentCount, 0, "wrong number of arguments for 'sin': got 2 argument(s)" },
    { "1 + clamp(1)", ErrorCode::WrongArgumentCount, 4, "wrong number of arguments for 'clamp': got 1 argument(s)" },
    { "pi = 1", ErrorCode::AssignToConstant, 0, "cannot assign to constant 'pi'" },
    { "clamp(0, 1, 0)", ErrorCode::FunctionError, 0,
      "error in function evaluation 'clamp': upper bound smaller than lower bound" },
  };
} // namespace

TEST( errors, every_code_message_position ) {
  for ( auto const & ec : cases ) {
    Calc       c;
    bool const failed = c.parse( ec.input );
    std::string const ctx{ std::string( "input: \"" ) + ec.input + "\"" };
    t::report( failed, ctx, "no error", std::source_location::current() );
    t::report( c.error_code() == ec.code, ctx, "code: " + t::show( c.error_code() ), std::source_location::current() );
    t::report( c.error_position() == ec.position, ctx, "position: " + std::to_string( c.error_position() ),
               std::source_location::current() );
    t::report( c.error_message() == ec.message, ctx, "message: " + c.error_message(), std::source_location::current() );

    // eval throws the same information
    Calc e;
    try {
      (void) e.eval( ec.input );
      t::report( false, ctx, "eval did not throw", std::source_location::current() );
    } catch ( calc::Error const & x ) {
      t::report( x.code() == ec.code && x.position() == ec.position && x.what() == std::string( ec.message ), ctx,
                 std::string( "eval: " ) + x.what(), std::source_location::current() );
    }
    // the calculator is usable after the error
    t::report( !c.parse( "1+1" ) && c.get_value() == 2 && c.no_error(), ctx, "not usable after error",
               std::source_location::current() );
  }
}

TEST( errors, every_code_is_reachable ) {
  std::set<ErrorCode> seen;
  for ( auto const & ec : cases ) seen.insert( ec.code );
  // the remaining codes are produced by other inputs
  Calc c;
  seen.insert( t::code_of( c, std::string( 200, '(' ) + "1" ) );           // NestingTooDeep
  c.set_unary_fun( "throw_int", []( double ) -> double { throw 1; } );
  seen.insert( t::code_of( c, "throw_int(1)" ) );                          // UnknownError
  std::istringstream in( "include \"no_such_file.calc\"\n" );
  c.parse_stream( in );
  seen.insert( c.diagnostics().at( 0 ).code );                             // IncludeError
  seen.insert( ErrorCode::NoError );
  CHECK_EQ( seen.size(), std::size_t( 17 ) );                              // all of them
}

TEST( errors, nesting_too_deep ) {
  Calc c;
  CHECK( !c.parse( std::string( 80, '(' ) + "1" + std::string( 80, ')' ) ) );
  CHECK_CODE( c, std::string( 100, '(' ) + "1" + std::string( 100, ')' ), ErrorCode::NestingTooDeep );
  CHECK_EQ( c.error_message(), std::string( "expression nested too deeply" ) );
  CHECK_CODE( c, std::string( 1000000, '(' ), ErrorCode::NestingTooDeep );   // no stack overflow
  CHECK_CODE( c, std::string( 1000000, '-' ) + "1", ErrorCode::NestingTooDeep );
  CHECK_CODE( c, std::string( 1000000, '!' ) + "1", ErrorCode::NestingTooDeep );
  std::string chain{ "2" };
  for ( int i = 0; i < 100000; ++i ) chain += "^1";
  CHECK_CODE( c, chain, ErrorCode::NestingTooDeep );
  std::string calls;
  for ( int i = 0; i < 100000; ++i ) calls += "sin(";
  CHECK_CODE( c, calls, ErrorCode::NestingTooDeep );
  std::string idx{ "K" };
  for ( int i = 0; i < 100000; ++i ) idx += "[K";
  CHECK_CODE( c, idx, ErrorCode::NestingTooDeep );
  // long but flat input is fine
  std::string flat{ "0" };
  for ( int i = 0; i < 100000; ++i ) flat += "+1";
  CHECK( !c.parse( flat ) && c.get_value() == 100000 );
  CHECK_EQ( c.eval( "1+1" ), 2.0 );
}

TEST( errors, report_error_layout_for_every_case ) {
  for ( auto const & ec : cases ) {
    Calc c;
    c.parse( ec.input );
    std::ostringstream os;
    c.report_error( os );
    std::string const s{ os.str() };
    // message, "\t: <line>", "\t: ---^"
    std::string const line1{ ec.message };
    std::string_view const in{ ec.input };
    std::size_t const      nl{ in.find( '\n' ) };
    std::string const      line2{ "\t: " + std::string( in.substr( 0, nl ) ) };
    std::string const      line3{ "\t: " + std::string( ec.position, '-' ) + "^" };
    std::string const      expected{ line1 + "\n" + line2 + "\n" + line3 + "\n" };
    t::report( s == expected, ec.input, "got:\n" + s + "expected:\n" + expected, std::source_location::current() );
  }
}

TEST( errors, stopping_point_and_partial_effects ) {
  Calc c;
  CHECK( c.parse( "a = 1; b = 2 * a; c = 1/0; d = 4" ) );
  CHECK( c.exist( "a" ) && c.exist( "b" ) && !c.exist( "c" ) && !c.exist( "d" ) );
  CHECK_EQ( c.get_value(), 2.0 );
  // an error inside an argument list leaves the earlier assignments
  CHECK( c.parse( "max(e1 = 1, e2 = foo)" ) );
  CHECK( c.exist( "e1" ) && !c.exist( "e2" ) );
  // a failing definition does not define anything
  CHECK( c.parse( "f(x) = x +" ) );
  CHECK( !c.exist_user_fun( "f" ) );
  // a failing index assignment does not create the variable
  CHECK( c.parse( "K[1/0] = 1" ) );
  CHECK_EQ( c.variables_map().count( "K" ), std::size_t( 0 ) );
}

TEST( errors, first_error_wins_over_lookahead ) {
  Calc c;
  c.set( "a", 1 );
  CHECK_CODE( c, "a[1)2e]", ErrorCode::ExpectedCloseBracket );
  CHECK_EQ( c.error_position(), std::size_t( 3 ) );
  CHECK_CODE( c, "f(1e) = 2", ErrorCode::UnknownVariable ); // same as the expression f(1e)
  CHECK_CODE( c, "K[1e] = 2", ErrorCode::InvalidNumber );
  CHECK_EQ( c.error_position(), std::size_t( 2 ) );
}

TEST( errors, multiline_positions ) {
  Calc c;
  c.parse( "a = 1\nb = 2\nc = (3" );
  CHECK_EQ( c.error_code(), ErrorCode::ExpectedClosePar );
  CHECK_EQ( c.error_position(), std::size_t( 18 ) );
  std::ostringstream os;
  c.report_error( os );
  CHECK_EQ( os.str(), std::string( "expected ')' but found 'end of input'\n\t: c = (3\n\t: ------^\n" ) );
}
