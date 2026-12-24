// Suite "language": operators, precedence, associativity, numbers, names,
// statements, conditions, indexed variables, functions defined in the input.

#include "check.hh"
#include "expr_ast.hh"

#include <numbers>

using Calc = calc::Calculator<double>;
using calc::ErrorCode;

namespace {
  double ev( std::string_view s ) {
    Calc c;
    return c.eval( s );
  }
  ErrorCode err( std::string_view s ) {
    Calc c;
    return t::code_of( c, s );
  }
} // namespace

/*--------------------------------------------------------------------------*/

TEST( language, operator_values ) {
  struct Case {
    char const * expr;
    double       value;
  };
  Case const cases[] = {
    { "1+2", 3 },        { "5-7", -2 },       { "3*4", 12 },       { "7/2", 3.5 },     { "7%3", 1 },
    { "-7%3", -1 },      { "7%-3", 1 },       { "7.5%2", 1.5 },    { "2^10", 1024 },   { "2**10", 1024 },
    { "4^0.5", 2 },      { "2^-2", 0.25 },    { "0^0", 1 },        { "+5", 5 },        { "-5", -5 },
    { "--5", 5 },        { "-+-5", 5 },       { "!0", 1 },         { "!3", 0 },        { "!-3", 0 },
    { "!!7", 1 },        { "1<2", 1 },        { "2<2", 0 },        { "2<=2", 1 },      { "3<=2", 0 },
    { "3>2", 1 },        { "2>2", 0 },        { "2>=2", 1 },       { "1>=2", 0 },      { "2==2", 1 },
    { "2==3", 0 },       { "2!=3", 1 },       { "2!=2", 0 },       { "1&&1", 1 },      { "1&&0", 0 },
    { "0&&1", 0 },       { "2&&-3", 1 },      { "0||0", 0 },       { "0||5", 1 },      { "5||0", 1 },
    { "0.5&&0.25", 1 },  { "(1)", 1 },        { "((((2))))", 2 },  { "12-(2-2)", 12 }, { "12-2-2", 8 },
  };
  for ( auto const & [e, v] : cases ) {
    Calc         c;
    double const got = c.eval( e );
    t::report( got == v, e, "got " + t::show( got ) + " expected " + t::show( v ), std::source_location::current() );
  }
}

TEST( language, associativity_and_precedence_by_hand ) {
  CHECK_EQ( ev( "2-3-4" ), -5.0 );             // left
  CHECK_EQ( ev( "64/4/2" ), 8.0 );             // left
  CHECK_EQ( ev( "100%7%3" ), 2.0 );            // (100%7)%3 = 2%3
  CHECK_EQ( ev( "2^3^2" ), 512.0 );            // right
  CHECK_EQ( ev( "2**3^2" ), 512.0 );           // ^ and ** are the same operator
  CHECK_EQ( ev( "-2^2" ), 4.0 );               // unary binds tighter than ^
  CHECK_EQ( ev( "-(2^2)" ), -4.0 );
  CHECK_EQ( ev( "2^-1^2" ), 2.0 );             // 2^((-1)^2)
  CHECK_EQ( ev( "2*3^2" ), 18.0 );
  CHECK_EQ( ev( "2+3*4^2" ), 50.0 );
  CHECK_EQ( ev( "1+2<4" ), 1.0 );              // arithmetic before comparison
  CHECK_EQ( ev( "1<2==1" ), 1.0 );             // relation before equality
  CHECK_EQ( ev( "3<2<1" ), 1.0 );              // (3<2)<1 = 0<1
  CHECK_EQ( ev( "1==1==1" ), 1.0 );
  CHECK_EQ( ev( "2==2==2" ), 0.0 );            // (2==2)==2 = 1==2
  CHECK_EQ( ev( "1||0&&0" ), 1.0 );            // && before ||
  CHECK_EQ( ev( "(1||0)&&0" ), 0.0 );
  CHECK_EQ( ev( "!1==0" ), 1.0 );              // (!1)==0
  CHECK_EQ( ev( "!(1==0)" ), 1.0 );
  CHECK_EQ( ev( "-3%2" ), -1.0 );              // (-3)%2
  CHECK_EQ( ev( "2*5%3" ), 1.0 );              // (2*5)%3
  CHECK_EQ( ev( "2+5%3" ), 4.0 );
}

// Every pair of binary operators, both groupings, against the reference model.
TEST( language, precedence_matrix ) {
  using ref::Op;
  Op const ops[] = { Op::Or, Op::And, Op::Eq, Op::Ne, Op::Lt, Op::Le, Op::Gt,
                     Op::Ge, Op::Add, Op::Sub, Op::Mul, Op::Div, Op::Mod, Op::Pow };
  double const triples[][3] = { { 7, 3, 2 }, { 0, 3, 2 }, { 2, 0, 5 }, { 1, 1, 0 }, { 3, 3, 3 }, { 0.5, 2, 3 } };
  ref::Printer const minimal{ true, nullptr };
  ref::Printer const full{ false, nullptr };
  int                compared{ 0 };
  for ( Op o1 : ops )
    for ( Op o2 : ops )
      for ( auto const & v : triples )
        for ( int grouping : { 0, 1 } ) {
          ref::P const a = ref::num( v[0] ), b = ref::num( v[1] ), c = ref::num( v[2] );
          ref::P const tree = grouping == 0 ? ref::bin( o2, ref::bin( o1, a, b ), c ) : ref::bin( o1, a, ref::bin( o2, b, c ) );
          for ( auto const * pr : { &minimal, &full } ) {
            std::string const text = ( *pr )( tree );
            Calc              calc;
            bool const        calc_err = calc.parse( text );
            try {
              double const expected = ref::eval( tree, {} );
              t::report( !calc_err && t::same( calc.get_value(), expected ), text,
                         "calc: " + ( calc_err ? calc.error_message() : t::show( calc.get_value() ) ) +
                           "  reference: " + t::show( expected ),
                         std::source_location::current() );
            } catch ( ref::Fail const & f ) {
              t::report( calc_err && calc.error_code() == f.code, text, "calc: " + calc.error_message(),
                         std::source_location::current() );
            }
            ++compared;
          }
        }
  CHECK_EQ( compared, 14 * 14 * 6 * 2 * 2 );
}

/*--------------------------------------------------------------------------*/

TEST( language, numbers ) {
  struct Case {
    char const * text;
    double       value;
  };
  Case const ok[] = {
    { "0", 0 },         { "007", 7 },        { "12", 12 },          { "0.5", 0.5 },     { ".5", 0.5 },
    { "5.", 5 },        { "1e3", 1000 },     { "1E3", 1000 },       { "1e+3", 1000 },   { "1e-3", 0.001 },
    { "1.5e2", 150 },   { ".5e1", 5 },       { "2.e1", 20 },        { "0.1", 0.1 },     { "123456789012345678", 123456789012345678.0 },
    { "1.7976931348623157e308", 1.7976931348623157e308 },
    { "2.2250738585072014e-308", 2.2250738585072014e-308 },
    { "4.9406564584124654e-324", 4.9406564584124654e-324 },
  };
  for ( auto const & [s, v] : ok ) {
    Calc       c;
    bool const e = c.parse( s );
    t::report( !e && t::same( c.get_value(), v ), s, e ? c.error_message() : t::show( c.get_value() ),
               std::source_location::current() );
  }
  CHECK_EQ( err( "1e" ), ErrorCode::InvalidNumber );
  CHECK_EQ( err( "1e+" ), ErrorCode::InvalidNumber );
  CHECK_EQ( err( "1e-x" ), ErrorCode::InvalidNumber );
  CHECK_EQ( err( "1E" ), ErrorCode::InvalidNumber );
  CHECK_EQ( err( "1e999" ), ErrorCode::InvalidNumber );
  CHECK_EQ( err( "1e-999" ), ErrorCode::InvalidNumber );
  CHECK_EQ( err( "." ), ErrorCode::BadPosition );
  CHECK_EQ( err( "1.2.3" ), ErrorCode::ExpectedSeparator );
  CHECK_EQ( err( "0x10" ), ErrorCode::ExpectedSeparator ); // no hexadecimal
  CHECK_EQ( err( "1,5" ), ErrorCode::ExpectedSeparator );  // no decimal comma
  CHECK_EQ( err( "2e" ), ErrorCode::InvalidNumber );      // not 2*e
  Calc c;
  c.parse( "1e999" );
  CHECK_EQ( c.error_message(), std::string( "invalid number '1e999'" ) );
}

TEST( language, names ) {
  Calc c;
  CHECK_EQ( c.eval( "a1_b2 = 3; a1_b2" ), 3.0 );
  CHECK_EQ( c.eval( "Abc = 1; abc = 2; Abc" ), 1.0 ); // case sensitive
  CHECK_EQ( c.eval( "x_ = 5" ), 5.0 );
  CHECK_EQ( c.eval( "longname_with_many_parts_123 = 9" ), 9.0 );
  CHECK_EQ( err( "_x = 1" ), ErrorCode::BadPosition );
  CHECK_EQ( err( "1x = 1" ), ErrorCode::ExpectedSeparator );
  CHECK_EQ( err( "\xc3\xa0 = 1" ), ErrorCode::BadPosition ); // non-ASCII letter
  // variable and function with the same name
  CHECK_EQ( c.eval( "sin = 2; sin(0) + sin" ), 2.0 );
  CHECK_EQ( c.eval( "max = 10; max(1, 2, 3) + max" ), 13.0 );
  CHECK_CODE( c, "cos", ErrorCode::ExpectedOpenPar );
  CHECK_CODE( c, "cos + 1", ErrorCode::ExpectedOpenPar );
  CHECK_CODE( c, "undefined_thing", ErrorCode::UnknownVariable );
  CHECK_CODE( c, "undefined_thing(1)", ErrorCode::UnknownVariable );
  CHECK_EQ( c.error_message(), std::string( "unknown variable or function 'undefined_thing'" ) );
  CHECK_CODE( c, "x_(1)", ErrorCode::ExpectedSeparator ); // a variable followed by '('
}

TEST( language, separators_blanks_comments ) {
  CHECK_EQ( ev( "1;2;3" ), 3.0 );
  CHECK_EQ( ev( "1\n2\n3" ), 3.0 );
  CHECK_EQ( ev( "1\r\n2\r\n" ), 2.0 );        // CRLF line ends
  CHECK_EQ( ev( ";;;\n\n;7;;\n" ), 7.0 );
  CHECK_EQ( ev( " \t\v\f\r1 \t+\v2\f " ), 3.0 );
  CHECK_EQ( ev( "1 # comment" ), 1.0 );
  CHECK_EQ( ev( "1 # comment ; 99" ), 1.0 );
  CHECK_EQ( ev( "# only\n5" ), 5.0 );
  CHECK_EQ( ev( "5 #a\n#b\n6 #c" ), 6.0 );
  CHECK_EQ( ev( "1 + \\\n 2" ), 3.0 );         // continuation
  CHECK_EQ( ev( "1 + \\   # note\n 2" ), 3.0 );
  CHECK_EQ( ev( "1 + \\\n\\\n 2" ), 3.0 );
  CHECK_EQ( ev( "4 \\" ), 4.0 );              // backslash at the very end
  CHECK_EQ( err( "1 \\ 2" ), ErrorCode::ExpectedSeparator );
  CHECK_EQ( err( "1 + \\ 2" ), ErrorCode::BadPosition );
  CHECK_EQ( err( "1 + \n 2" ), ErrorCode::UnexpectedEnd );
  CHECK_EQ( err( "1 2" ), ErrorCode::ExpectedSeparator );
  CHECK_EQ( err( "(1) (2)" ), ErrorCode::ExpectedSeparator );
}

TEST( language, assignment ) {
  Calc c;
  CHECK_EQ( c.eval( "a = 1" ), 1.0 );
  CHECK_EQ( c.eval( "a = a + 1" ), 2.0 );
  CHECK_EQ( c.eval( "b = c = d = 4" ), 4.0 );
  CHECK( c.get( "b" ) == 4.0 && c.get( "c" ) == 4.0 && c.get( "d" ) == 4.0 );
  CHECK_EQ( c.eval( "(e2 = 3) * 2" ), 6.0 );
  CHECK_EQ( c.eval( "max(f1 = 1, f2 = 2)" ), 2.0 );
  CHECK( c.exist( "f1" ) && c.exist( "f2" ) );
  CHECK_EQ( c.eval( "g = 1 < 2" ), 1.0 );
  CHECK_EQ( c.eval( "h = 0 || 3" ), 1.0 );
  CHECK_EQ( c.eval( "k = if(1, 5, 6)" ), 5.0 );
  CHECK_EQ( c.eval( "a == 2" ), 1.0 );        // comparison, not assignment
  CHECK_EQ( c.get( "a" ), 2.0 );
  CHECK_EQ( err( "= 1" ), ErrorCode::BadPosition );
  CHECK_EQ( err( "1 = 1" ), ErrorCode::ExpectedSeparator );
  CHECK_EQ( err( "(pi) = 1" ), ErrorCode::ExpectedSeparator );
  CHECK_EQ( err( "(a) = 1" ), ErrorCode::UnknownVariable );
  CHECK_EQ( err( "a + b = 1" ), ErrorCode::UnknownVariable );
  CHECK_EQ( err( "x =" ), ErrorCode::UnexpectedEnd );
  CHECK_EQ( err( "x == " ), ErrorCode::UnknownVariable );
}

TEST( language, short_circuit_and_if ) {
  Calc c;
  c.set( "x", 0 );
  CHECK_EQ( c.eval( "x != 0 && 1/x > 2" ), 0.0 );
  CHECK_EQ( c.eval( "x == 0 || 1/x > 2" ), 1.0 );
  CHECK_EQ( c.eval( "0 && undefined_name" ), 0.0 );         // not looked up
  CHECK_EQ( c.eval( "1 || undefined_fn(1, 2)" ), 1.0 );
  CHECK_EQ( c.eval( "0 && (s1 = 1)" ), 0.0 );
  CHECK( !c.exist( "s1" ) );
  CHECK_EQ( c.eval( "1 && (s2 = 1)" ), 1.0 );
  CHECK( c.exist( "s2" ) );
  CHECK_CODE( c, "1 && 1/x", ErrorCode::DivideByZero );    // evaluated when needed
  CHECK_CODE( c, "0 && (1 + )", ErrorCode::BadPosition );  // syntax still checked

  CHECK_EQ( c.eval( "if(1, 2, 3)" ), 2.0 );
  CHECK_EQ( c.eval( "if(0, 2, 3)" ), 3.0 );
  CHECK_EQ( c.eval( "if(-0.5, 2, 3)" ), 2.0 );
  CHECK_EQ( c.eval( "if(x == 0, 0, 1/x)" ), 0.0 );
  CHECK_EQ( c.eval( "if(x, 1/x, 7)" ), 7.0 );
  CHECK_EQ( c.eval( "if(1, 1, if(0, 2, 3))" ), 1.0 );
  CHECK_EQ( c.eval( "if(0, 1, if(0, 2, 3))" ), 3.0 );
  CHECK_EQ( c.eval( "if(0, t1 = 1, t2 = 2)" ), 2.0 );
  CHECK( !c.exist( "t1" ) && c.exist( "t2" ) );
  CHECK_EQ( c.eval( "if(1, 5, sqrt(-1, 2, 3))" ), 5.0 );    // wrong arity in the skipped branch
  CHECK_EQ( c.eval( "2 * if(1 < 2, 3, 4) + 1" ), 7.0 );
  CHECK_CODE( c, "if(1, 2)", ErrorCode::ExpectedComma );
  CHECK_CODE( c, "if(1, 2, 3, 4)", ErrorCode::ExpectedClosePar );
  CHECK_CODE( c, "if(1 2, 3)", ErrorCode::ExpectedComma );
  CHECK_CODE( c, "if 1", ErrorCode::ExpectedOpenPar );
  CHECK_CODE( c, "if", ErrorCode::ExpectedOpenPar );
  CHECK_CODE( c, "if(0, 1, 1/0)", ErrorCode::DivideByZero );
  CHECK_EQ( c.eval( "if = 4; if(if, if, 0)" ), 4.0 );    // a variable named if
}

TEST( language, nan_and_infinity_semantics ) {
  Calc c;
  c.set( "nan", std::numeric_limits<double>::quiet_NaN() );
  c.set( "inf", std::numeric_limits<double>::infinity() );
  CHECK_EQ( c.eval( "nan == nan" ), 0.0 );
  CHECK_EQ( c.eval( "nan != nan" ), 1.0 );
  CHECK_EQ( c.eval( "nan < 1 || nan >= 1" ), 0.0 );
  CHECK_EQ( c.eval( "!nan" ), 0.0 );                  // NaN is true (not zero)
  CHECK_EQ( c.eval( "if(nan, 1, 2)" ), 1.0 );
  CHECK_EQ( c.eval( "inf > 1e308" ), 1.0 );
  CHECK_EQ( c.eval( "1/inf" ), 0.0 );
  CHECK( std::isnan( c.eval( "sqrt(-1)" ) ) );
  CHECK( std::isnan( c.eval( "inf - inf" ) ) );
  CHECK_EQ( c.eval( "-inf < 0" ), 1.0 );
  CHECK_CODE( c, "1/(inf-inf+0*0)", ErrorCode::NoError );
  c.set( "nz", -0.0 );
  CHECK_CODE( c, "1/nz", ErrorCode::DivideByZero );   // -0 is zero
  CHECK_CODE( c, "1%nz", ErrorCode::DivideByZero );
}

/*--------------------------------------------------------------------------*/

TEST( language, indexed_variables ) {
  Calc c;
  CHECK_EQ( c.eval( "i = 2; K@i = 5; K[i+1] = 6; K@3 + K[2]" ), 11.0 );
  CHECK( c.exist( "K2" ) && c.exist( "K3" ) );
  CHECK_EQ( c.eval( "A[1][2] = 7; A[1][2]" ), 7.0 );
  CHECK( c.exist( "A1_2" ) );
  CHECK_EQ( c.eval( "A[11][2] = 8; A[1][12] = 9; A[11][2] + A[1][12]" ), 17.0 );
  CHECK_EQ( c.eval( "B@i[3] = 4; B@i[3]" ), 4.0 );   // `@` index, then bracket
  CHECK( c.exist( "B2_3" ) && !c.exist( "B23" ) );
  CHECK_EQ( c.eval( "L[K[2]] = 1; L5" ), 1.0 );       // nested
  CHECK_EQ( c.eval( "M[0] = 1; M[-0] + M[0.0]" ), 2.0 );
  CHECK_EQ( c.eval( "N[-3] = 1" ), 1.0 );
  CHECK( c.exist( "N-3" ) );
  CHECK_EQ( c.eval( "P[1.5] = 2; P[3/2]" ), 2.0 );
  CHECK( c.exist( "P1.5" ) );
  CHECK_EQ( c.eval( "Q[1e6] = 3" ), 3.0 );
  CHECK( c.exist( "Q1000000" ) );
  CHECK_EQ( c.eval( "R[1e300] = 3" ), 3.0 );
  CHECK( c.exist( "R1e+300" ) );
  CHECK_EQ( c.eval( "S[i = 9] = 1; i" ), 9.0 );        // assignment inside the index
  CHECK( c.exist( "S9" ) );
  CHECK_EQ( c.eval( "T[ 2 ] [ 3 ] = 1" ), 1.0 );       // blanks
  CHECK( c.exist( "T2_3" ) );

  CHECK_CODE( c, "U[1", ErrorCode::ExpectedCloseBracket );
  CHECK_CODE( c, "U[1 = 2", ErrorCode::ExpectedCloseBracket );
  CHECK_CODE( c, "U[]", ErrorCode::BadPosition );
  CHECK_CODE( c, "U[1]", ErrorCode::UnknownVariable );
  CHECK_EQ( c.error_message(), std::string( "unknown variable or function 'U1'" ) );
  CHECK_CODE( c, "U@nope = 1", ErrorCode::UnknownVariable );
  CHECK_EQ( c.error_position(), std::size_t( 2 ) );
  CHECK_CODE( c, "V@ = 1", ErrorCode::UnknownVariable );
  CHECK_CODE( c, "V@a@b = 1", ErrorCode::UnknownVariable );
  CHECK_CODE( c, "W[1/0] = 1", ErrorCode::DivideByZero );
  CHECK_CODE( c, "]", ErrorCode::BadPosition );
}

/*--------------------------------------------------------------------------*/

TEST( language, functions_by_arity ) {
  Calc c;
  CHECK_EQ( c.eval( "max(4)" ), 4.0 );
  CHECK_EQ( c.eval( "max(1, 4)" ), 4.0 );
  CHECK_EQ( c.eval( "max(1, 4, 9, 2)" ), 9.0 );
  CHECK_EQ( c.eval( "min(5, 3, 8)" ), 3.0 );
  CHECK_EQ( c.eval( "sum(1)" ), 1.0 );
  CHECK_EQ( c.eval( "sum(1, 2, 3, 4, 5)" ), 15.0 );
  CHECK_EQ( c.eval( "mean(2, 4)" ), 3.0 );
  CHECK_EQ( c.eval( "clamp(1.5, 0, 1)" ), 1.0 );
  CHECK_EQ( c.eval( "clamp(-1, 0, 1)" ), 0.0 );
  CHECK_EQ( c.eval( "clamp(0.25, 0, 1)" ), 0.25 );
  CHECK_EQ( c.eval( "clamp(3, 3, 3)" ), 3.0 );
  CHECK_CODE( c, "clamp(0, 1, 0)", ErrorCode::FunctionError );
  CHECK_EQ( c.error_message(), std::string( "error in function evaluation 'clamp': upper bound smaller than lower bound" ) );
  CHECK_CODE( c, "max()", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "sin()", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "sin(1, 2)", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "atan2(1)", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "atan2(1, 2, 3)", ErrorCode::WrongArgumentCount );
  CHECK_EQ( c.error_message(), std::string( "wrong number of arguments for 'atan2': got 3 argument(s)" ) );
  CHECK_CODE( c, "sin(1 2)", ErrorCode::ExpectedClosePar );
  CHECK_CODE( c, "atan2(1 2)", ErrorCode::ExpectedComma );
  CHECK_CODE( c, "atan2(1, 2 3)", ErrorCode::ExpectedClosePar );
  CHECK_CODE( c, "max(1, 2 3)", ErrorCode::ExpectedComma );
  CHECK_CODE( c, "max(1,)", ErrorCode::BadPosition );
  CHECK_CODE( c, "max(,1)", ErrorCode::BadPosition );
  CHECK_CODE( c, "sin(", ErrorCode::UnexpectedEnd );
  CHECK_CODE( c, "sin(1", ErrorCode::ExpectedClosePar );
  CHECK_EQ( c.eval( "sin ( 0 )" ), 0.0 );       // blanks before '('
}

TEST( language, functions_defined_in_input ) {
  Calc c;
  CHECK( !c.parse( "sq(x) = x*x" ) );
  CHECK_EQ( c.eval( "sq(3) + sq(-2)" ), 13.0 );
  CHECK_EQ( c.eval( "hyp(a, b) = sqrt(sq(a) + sq(b)); hyp(3, 4)" ), 5.0 );
  CHECK_EQ( c.eval( "k0() = 42; k0() + 1" ), 43.0 );
  CHECK_EQ( c.eval( "three(a, b, c) = a*100 + b*10 + c; three(1, 2, 3)" ), 123.0 );

  // late binding of globals, local parameters
  CHECK_EQ( c.eval( "k = 2; h(x) = k*x; h(5)" ), 10.0 );
  CHECK_EQ( c.eval( "k = 3; h(5)" ), 15.0 );
  CHECK_EQ( c.eval( "x = 100; sq(2) + x" ), 104.0 );
  CHECK_EQ( c.eval( "x = 10; hh(t) = x*t; ff(x) = hh(1); ff(2)" ), 10.0 );   // parameters are not dynamic
  CHECK_EQ( c.eval( "x = 1; gset(y) = (x = y); fset(x) = gset(5); fset(2); x" ), 5.0 );
  CHECK_EQ( c.eval( "loc(x) = (x = x + 1) * 2; x = 7; loc(1) + x" ), 11.0 ); // assignment to a parameter is local
  CHECK_EQ( c.eval( "glob(t) = (newvar = t); glob(4); newvar" ), 4.0 );        // others are global
  CHECK_EQ( c.eval( "cst(pi) = pi * 2; cst(3)" ), 6.0 );                       // a parameter may shadow a constant
  CHECK_EQ( c.eval( "idx(j) = K@j + K[j]; K1 = 5; idx(1)" ), 10.0 );           // indices see parameters

  // recursion, mutual recursion, late definition
  CHECK_EQ( c.eval( "fact(n) = if(n <= 1, 1, n*fact(n-1)); fact(10)" ), 3628800.0 );
  CHECK_EQ( c.eval( "fib(n) = if(n < 2, n, fib(n-1) + fib(n-2)); fib(15)" ), 610.0 );
  CHECK_EQ( c.eval( "iseven(n) = if(n == 0, 1, isodd(n-1)); isodd(n) = if(n == 0, 0, iseven(n-1)); iseven(10)" ), 1.0 );
  CHECK_CODE( c, "deep(n) = deep(n+1); deep(0)", ErrorCode::NestingTooDeep );
  CHECK_EQ( c.error_message(), std::string( "expression nested too deeply" ) );
  CHECK_EQ( c.eval( "fact(30) > 1e32" ), 1.0 );

  // redefinition and priority
  CHECK_EQ( c.eval( "sq(x) = 2*x; sq(4)" ), 8.0 );
  CHECK_EQ( c.eval( "sin(x) = 99; sin(0)" ), 99.0 );        // hides the C++ sin(x)
  CHECK_EQ( c.eval( "atan2(1, 1) > 0" ), 1.0 );
  c.set_unary_fun( "sin", []( double v ) { return std::sin( v ); } ); // later C++ registration wins
  CHECK_EQ( c.eval( "sin(0)" ), 0.0 );
  CHECK( !c.exist_user_fun( "sin" ) );
  CHECK_EQ( c.eval( "max(a, b) = 0; max(5, 6) + max(1, 2, 3)" ), 3.0 ); // only the 2-argument max is hidden

  // errors
  CHECK_CODE( c, "sq(1, 2)", ErrorCode::WrongArgumentCount );
  CHECK_CODE( c, "bad(x) = x +", ErrorCode::UnexpectedEnd );
  CHECK( !c.exist_user_fun( "bad" ) );
  CHECK_CODE( c, "dup(x, x) = x", ErrorCode::BadPosition );
  CHECK_CODE( c, "at@x(y) = y", ErrorCode::BadPosition );
  CHECK_CODE( c, "p(x@1) = 1", ErrorCode::BadPosition );
  CHECK_CODE( c, "u(x) = x / 0; 1 + u(1)", ErrorCode::FunctionError );
  CHECK_EQ( c.error_message(), std::string( "error in function evaluation 'u': division by zero" ) );
  CHECK_EQ( c.error_position(), std::size_t( 18 ) );
  CHECK_CODE( c, "v(x) = undefined_v * x; v(1)", ErrorCode::FunctionError );
  CHECK_EQ( c.error_message(), std::string( "error in function evaluation 'v': unknown variable or function 'undefined_v'" ) );
  CHECK_CODE( c, "w1(x) = 1/x; w2(x) = w1(x); w2(0)", ErrorCode::FunctionError );
  CHECK_EQ( c.error_message(), std::string( "error in function evaluation 'w2': division by zero" ) );
  CHECK_CODE( c, "x = nd(y) = 3", ErrorCode::BadPosition );        // definition not a whole statement
  CHECK( !c.exist_user_fun( "nd" ) );
  CHECK_CODE( c, "outer(y) = inner(x) = 1", ErrorCode::BadPosition );
  CHECK_CODE( c, "(pd(x) = 1)", ErrorCode::BadPosition );
  CHECK_CODE( c, "if(1, id(x) = 1, 0)", ErrorCode::BadPosition );
  CHECK_CODE( c, "fn(x) = 1 2", ErrorCode::ExpectedSeparator );

  // the state is fully restored after errors inside bodies
  c.set( "x", 5 );
  CHECK_CODE( c, "z1(x) = 1/0; z1(3)", ErrorCode::FunctionError );
  CHECK_EQ( c.get( "x" ), 5.0 );
  std::ostringstream os;
  c.report_error( os );
  CHECK( os.str().find( "z1(x) = 1/0; z1(3)" ) != std::string::npos ); // outer input, not the body
  CHECK_EQ( c.eval( "2 + 2" ), 4.0 );

  // a definition does not change the value; get_value after definition only
  CHECK_EQ( c.eval( "77" ), 77.0 );
  CHECK_EQ( c.eval( "nn(x) = x" ), 77.0 );
}
