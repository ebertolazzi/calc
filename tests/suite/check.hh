// Minimal self-contained test framework for the calc test suite.
//
//   TEST(suite, name) { CHECK(...); CHECK_EQ(a, b); CHECK_THROWS_CODE(expr, code); }
//
// The runner (suite_main.cc) runs every test, or only the suites named on
// the command line, and returns non zero if any check failed.

#ifndef CALC_TEST_CHECK_HH
#define CALC_TEST_CHECK_HH

#include "calc.hh"

#include <cmath>
#include <functional>
#include <iostream>
#include <optional>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace t {

  struct Case {
    std::string           suite;
    std::string           name;
    std::function<void()> fn;
  };

  inline std::vector<Case> & registry() {
    static std::vector<Case> r;
    return r;
  }

  struct Registrar {
    Registrar( char const * suite, char const * name, void ( *fn )() ) { registry().push_back( { suite, name, fn } ); }
  };

  struct Stats {
    long checks{ 0 };
    long failures{ 0 };
    std::string current;
  };
  inline Stats & stats() {
    static Stats s;
    return s;
  }

  template <typename A>
  std::string show( A const & a ) {
    if constexpr ( requires( std::ostream & o ) { o << a; } ) {
      std::ostringstream os;
      os.precision( 21 );
      os << a;
      return os.str();
    } else if constexpr ( requires { a.has_value(); *a; } ) {
      return a.has_value() ? show( *a ) : std::string( "nullopt" );
    } else if constexpr ( std::is_enum_v<A> ) {
      return "enum(" + std::to_string( static_cast<long long>( a ) ) + ")";
    } else {
      return "<?>";
    }
  }

  inline std::string show( calc::ErrorCode c ) { return std::string( calc::to_string( c ) ); }

  inline void report( bool ok, std::string_view what, std::string const & extra, std::source_location loc ) {
    ++stats().checks;
    if ( ok ) return;
    ++stats().failures;
    std::cerr << loc.file_name() << ':' << loc.line() << ": [" << stats().current << "] FAILED: " << what;
    if ( !extra.empty() ) std::cerr << "\n      " << extra;
    std::cerr << '\n';
  }

  // Same value: both NaN, or equal with the same sign (distinguishes -0 and +0).
  template <typename T>
  bool same( T a, T b ) {
    if constexpr ( std::is_floating_point_v<T> ) {
      if ( std::isnan( a ) || std::isnan( b ) ) return std::isnan( a ) && std::isnan( b );
      return a == b && std::signbit( a ) == std::signbit( b );
    } else {
      return a == b;
    }
  }

  template <typename T>
  bool near( T a, T b, T rel ) {
    using std::abs;
    return abs( a - b ) <= rel * ( T( 1 ) + abs( b ) );
  }

  // Error code produced by parse() on a fresh or given calculator.
  template <typename C>
  calc::ErrorCode code_of( C & c, std::string_view s ) {
    c.parse( s );
    return c.error_code();
  }

} // namespace t

#define CALC_CAT2( a, b ) a##b
#define CALC_CAT( a, b ) CALC_CAT2( a, b )

#define TEST( SUITE, NAME )                                                              \
  static void           SUITE##_##NAME();                                               \
  static t::Registrar const CALC_CAT( reg_##SUITE##_##NAME, __LINE__ ){ #SUITE, #NAME, \
                                                                        &SUITE##_##NAME }; \
  static void SUITE##_##NAME()

#define CHECK( ... ) t::report( static_cast<bool>( __VA_ARGS__ ), #__VA_ARGS__, {}, std::source_location::current() )

#define CHECK_EQ( A, B )                                                                                  \
  do {                                                                                                    \
    auto const a_ = ( A );                                                                                \
    auto const b_ = ( B );                                                                                \
    t::report( a_ == b_, #A " == " #B, "left: " + t::show( a_ ) + "  right: " + t::show( b_ ),           \
               std::source_location::current() );                                                         \
  } while ( false )

#define CHECK_SAME( A, B )                                                                                \
  do {                                                                                                    \
    auto const a_ = ( A );                                                                                \
    auto const b_ = ( B );                                                                                \
    t::report( t::same( a_, b_ ), "same(" #A ", " #B ")", "left: " + t::show( a_ ) + "  right: " + t::show( b_ ), \
               std::source_location::current() );                                                         \
  } while ( false )

#define CHECK_NEAR( A, B, REL )                                                                           \
  do {                                                                                                    \
    auto const a_ = ( A );                                                                                \
    auto const b_ = ( B );                                                                                \
    t::report( t::near( a_, b_, decltype( a_ )( REL ) ), "near(" #A ", " #B ")",                          \
               "left: " + t::show( a_ ) + "  right: " + t::show( b_ ), std::source_location::current() ); \
  } while ( false )

// expr must throw calc::Error with the given code
#define CHECK_THROWS_CODE( EXPR, CODE )                                                                   \
  do {                                                                                                    \
    std::string got_ = "no exception";                                                                    \
    bool        ok_  = false;                                                                             \
    try {                                                                                                 \
      (void) ( EXPR );                                                                                    \
    } catch ( calc::Error const & e_ ) {                                                                  \
      ok_  = e_.code() == ( CODE );                                                                       \
      got_ = std::string( "calc::Error: " ) + e_.what();                                                  \
    } catch ( std::exception const & e_ ) {                                                               \
      got_ = std::string( "other exception: " ) + e_.what();                                              \
    }                                                                                                     \
    t::report( ok_, #EXPR " throws " #CODE, got_, std::source_location::current() );                     \
  } while ( false )

// expr must throw an exception of type TYPE
#define CHECK_THROWS_AS( EXPR, TYPE )                                                                     \
  do {                                                                                                    \
    bool ok_ = false;                                                                                     \
    try {                                                                                                 \
      (void) ( EXPR );                                                                                    \
    } catch ( TYPE const & ) {                                                                            \
      ok_ = true;                                                                                         \
    } catch ( ... ) {                                                                                     \
    }                                                                                                     \
    t::report( ok_, #EXPR " throws " #TYPE, {}, std::source_location::current() );                       \
  } while ( false )

// parse(S) on calculator C must fail with CODE
#define CHECK_CODE( C, S, CODE )                                                                          \
  do {                                                                                                    \
    auto const got_ = t::code_of( C, S );                                                                 \
    t::report( got_ == ( CODE ), "parse(" #S ") -> " #CODE, "got: " + t::show( got_ ) + " — " + ( C ).error_message(), \
               std::source_location::current() );                                                         \
  } while ( false )

#endif
