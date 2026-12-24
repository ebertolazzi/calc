// Suite "types": the calc::Number concept, float / long double, and user
// defined number types (with and without fmod and numeric_limits).

#include "check.hh"

#include <complex>
#include <limits>
#include <numbers>

using calc::ErrorCode;

namespace mynum {

  // A number type found by argument dependent lookup, with numeric_limits.
  struct Num {
    double v{ 0 };
    Num() = default;
    Num( int i ) : v( i ) {}
    Num( double d ) : v( d ) {}
    friend Num  operator+( Num a, Num b ) { return a.v + b.v; }
    friend Num  operator-( Num a, Num b ) { return a.v - b.v; }
    friend Num  operator*( Num a, Num b ) { return a.v * b.v; }
    friend Num  operator/( Num a, Num b ) { return a.v / b.v; }
    friend Num  operator-( Num a ) { return -a.v; }
    friend bool operator==( Num a, Num b ) { return a.v == b.v; }
    friend auto operator<=>( Num a, Num b ) { return a.v <=> b.v; }
    friend std::ostream & operator<<( std::ostream & o, Num n ) { return o << n.v; }
    friend std::istream & operator>>( std::istream & i, Num & n ) { return i >> n.v; }
  };
#define MYNUM_F1( F ) inline Num F( Num x ) { return std::F( x.v ); }
  MYNUM_F1( cos ) MYNUM_F1( sin ) MYNUM_F1( tan ) MYNUM_F1( acos ) MYNUM_F1( asin ) MYNUM_F1( atan )
  MYNUM_F1( cosh ) MYNUM_F1( sinh ) MYNUM_F1( tanh ) MYNUM_F1( exp ) MYNUM_F1( log ) MYNUM_F1( log10 )
  MYNUM_F1( sqrt ) MYNUM_F1( ceil ) MYNUM_F1( floor )
#undef MYNUM_F1
  inline Num atan2( Num a, Num b ) { return std::atan2( a.v, b.v ); }
  inline Num pow( Num a, Num b ) { return std::pow( a.v, b.v ); }
  inline Num fmod( Num a, Num b ) { return std::fmod( a.v, b.v ); }

  // Same, without fmod and without numeric_limits.
  struct Bare {
    double v{ 0 };
    Bare() = default;
    Bare( int i ) : v( i ) {}
    Bare( double d ) : v( d ) {}
    friend Bare operator+( Bare a, Bare b ) { return a.v + b.v; }
    friend Bare operator-( Bare a, Bare b ) { return a.v - b.v; }
    friend Bare operator*( Bare a, Bare b ) { return a.v * b.v; }
    friend Bare operator/( Bare a, Bare b ) { return a.v / b.v; }
    friend Bare operator-( Bare a ) { return -a.v; }
    friend bool operator==( Bare a, Bare b ) { return a.v == b.v; }
    friend auto operator<=>( Bare a, Bare b ) { return a.v <=> b.v; }
    friend std::ostream & operator<<( std::ostream & o, Bare n ) { return o << n.v; }
    friend std::istream & operator>>( std::istream & i, Bare & n ) { return i >> n.v; }
  };
#define MYNUM_F1( F ) inline Bare F( Bare x ) { return std::F( x.v ); }
  MYNUM_F1( cos ) MYNUM_F1( sin ) MYNUM_F1( tan ) MYNUM_F1( acos ) MYNUM_F1( asin ) MYNUM_F1( atan )
  MYNUM_F1( cosh ) MYNUM_F1( sinh ) MYNUM_F1( tanh ) MYNUM_F1( exp ) MYNUM_F1( log ) MYNUM_F1( log10 )
  MYNUM_F1( sqrt ) MYNUM_F1( ceil ) MYNUM_F1( floor )
#undef MYNUM_F1
  inline Bare atan2( Bare a, Bare b ) { return std::atan2( a.v, b.v ); }
  inline Bare pow( Bare a, Bare b ) { return std::pow( a.v, b.v ); }

  // Missing the stream operators: not a calc::Number.
  struct NoStream {
    double v{ 0 };
    NoStream() = default;
    NoStream( int i ) : v( i ) {}
    NoStream( double d ) : v( d ) {}
    friend NoStream operator+( NoStream a, NoStream b ) { return a.v + b.v; }
    friend NoStream operator-( NoStream a, NoStream b ) { return a.v - b.v; }
    friend NoStream operator*( NoStream a, NoStream b ) { return a.v * b.v; }
    friend NoStream operator/( NoStream a, NoStream b ) { return a.v / b.v; }
    friend NoStream operator-( NoStream a ) { return -a.v; }
    friend bool     operator==( NoStream a, NoStream b ) { return a.v == b.v; }
    friend auto     operator<=>( NoStream a, NoStream b ) { return a.v <=> b.v; }
  };

} // namespace mynum

template <>
class std::numeric_limits<mynum::Num> : public std::numeric_limits<double> {};

/*--------------------------------------------------------------------------*/

TEST( types, concept ) {
  static_assert( calc::Number<float> && calc::Number<double> && calc::Number<long double> );
  static_assert( calc::Number<mynum::Num> && calc::Number<mynum::Bare> );
  static_assert( !calc::Number<int> && !calc::Number<long> && !calc::Number<unsigned> && !calc::Number<bool> );
  static_assert( !calc::Number<char> && !calc::Number<long long> );
  static_assert( !calc::Number<std::string> );
  static_assert( !calc::Number<std::complex<double>> );   // not ordered
  static_assert( !calc::Number<mynum::NoStream> );
  static_assert( !calc::Number<double *> );
  CHECK( true );
}

TEST( types, float_calculator ) {
  calc::Calculator<float> c;
  CHECK_EQ( c.eval( "1/3" ), 1.0f / 3.0f );
  CHECK_EQ( c.eval( "0.1" ), 0.1f );                  // correctly rounded to float
  CHECK_EQ( c.eval( "pi" ), std::numbers::pi_v<float> );
  CHECK_EQ( c.eval( "16777217" ), 16777216.0f );      // rounds to the nearest float
  CHECK_CODE( c, "1e39", ErrorCode::InvalidNumber );  // out of range for float
  CHECK_EQ( c.eval( "7 % 3" ), 1.0f );
  CHECK_EQ( c.eval( "cbrt(27)" ), 3.0f );
  CHECK_EQ( c.eval( "i = 2; K[i] = 1; K2" ), 1.0f );
  std::ostringstream os;
  c.save( os );
  CHECK( os.str().find( "K2 = 1\n" ) != std::string::npos );
}

TEST( types, long_double_calculator ) {
  using LD = long double;
  calc::Calculator<LD> c;
  CHECK_EQ( c.eval( "pi" ), std::numbers::pi_v<LD> );
  CHECK_EQ( c.eval( "e" ), std::numbers::e_v<LD> );
  CHECK_EQ( c.eval( "0.1" ), 0.1L );                  // parsed at long double precision
  CHECK_EQ( c.eval( "1/3" ), 1.0L / 3.0L );
  CHECK_NEAR( c.eval( "sin(pi/6)" ), 0.5L, 1e-15L );
  CHECK_EQ( c.eval( "2^64" ), 18446744073709551616.0L );
  c.parse( "a = 1/3; b = 0.1" );
  std::ostringstream os;
  c.save( os );
  calc::Calculator<LD> r;
  std::istringstream   in( os.str() );
  CHECK_EQ( r.parse_stream( in ), std::size_t( 0 ) );
  CHECK_EQ( *r.get( "a" ), 1.0L / 3.0L );            // exact round trip
  CHECK_EQ( *r.get( "b" ), 0.1L );
}

TEST( types, user_type_with_adl ) {
  using mynum::Num;
  calc::Calculator<Num> c;
  CHECK( c.eval( "1 + 2*3" ) == Num( 7 ) );
  CHECK( c.eval( "2^10" ) == Num( 1024 ) );
  CHECK( c.eval( "sin(0) + cos(0)" ) == Num( 1 ) );
  CHECK( c.eval( "atan2(0, 1)" ) == Num( 0 ) );
  CHECK( c.eval( "7 % 3" ) == Num( 1 ) );             // fmod found by ADL
  CHECK( c.eval( "max(1, 5, 2)" ) == Num( 5 ) );
  CHECK( c.eval( "mean(1, 2)" ) == Num( 1.5 ) );
  CHECK( c.eval( "if(1 < 2 && !0, 10, 20)" ) == Num( 10 ) );
  CHECK( c.eval( "f(x) = x*x; f(3)" ) == Num( 9 ) );
  CHECK( c.eval( "pi" ) == Num( std::numbers::pi ) );
  CHECK( c.eval( "0.1" ) == Num( 0.1 ) );             // literal read with operator>>
  CHECK_CODE( c, "1/0", ErrorCode::DivideByZero );
  CHECK_CODE( c, "1e", ErrorCode::InvalidNumber );
  CHECK( !c.exist_unary_fun( "cbrt" ) && !c.exist_binary_fun( "fmod" ) ); // only for standard floating types
  // indices and save use max_digits10 because numeric_limits<Num> is specialized
  c.parse( "i = 1.0000001; K[i] = 1; j = 1.0000002; K[j] = 2; a = 1/3" );
  CHECK( c.eval( "K[i]" ) == Num( 1 ) && c.eval( "K[j]" ) == Num( 2 ) );
  std::ostringstream os;
  c.save( os );
  calc::Calculator<Num> r;
  std::istringstream    in( os.str() );
  CHECK_EQ( r.parse_stream( in ), std::size_t( 0 ) );
  CHECK( *r.get( "a" ) == Num( 1.0 / 3.0 ) );
}

TEST( types, user_type_without_fmod_and_limits ) {
  using mynum::Bare;
  calc::Calculator<Bare> c;
  CHECK( c.eval( "2 + 3" ) == Bare( 5 ) );
  CHECK_CODE( c, "7 % 3", ErrorCode::BadPosition );
  CHECK_EQ( c.error_message(), std::string( "unexpected token '%': '%' needs fmod for this number type" ) );
  // without numeric_limits the precision is raised until the text reads back
  c.parse( "a = 1/3; i = 1.0000001; K[i] = 1; j = 1.0000002; K[j] = 2" );
  CHECK( c.eval( "K[i]" ) == Bare( 1 ) && c.eval( "K[j]" ) == Bare( 2 ) ); // distinct indices
  CHECK( !c.exist( "K1" ) );
  std::ostringstream os;
  c.save( os );
  calc::Calculator<Bare> r;
  std::istringstream     in( os.str() );
  CHECK_EQ( r.parse_stream( in ), std::size_t( 0 ) );
  CHECK( *r.get( "a" ) == Bare( 1.0 / 3.0 ) );
  CHECK( *r.get( "i" ) == Bare( 1.0000001 ) );
  // non-finite values are written as comments for every number type
  c.parse( "big = 1e308 * 10; bad = sqrt(-1)" );
  std::ostringstream os2;
  c.save( os2 );
  CHECK( os2.str().find( "# not readable: big = inf\n" ) != std::string::npos );
  CHECK( os2.str().find( "# not readable: bad = nan\n" ) != std::string::npos );
}
