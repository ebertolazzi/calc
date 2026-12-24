// Suite "fuzz": randomized tests with fixed seeds (reproducible).
//
//  - differential: random expression trees are printed (with minimal or full
//    parentheses and random blanks), evaluated by calc and by the independent
//    reference model of expr_ast.hh; results must match bit for bit, errors
//    must have the same code;
//  - robustness: random and mutated inputs must never crash, hang or throw
//    anything but calc::Error, and must leave the calculator usable;
//  - round trip: random states saved with save() read back exactly.
//
// The number of iterations is multiplied by the environment variable
// CALC_FUZZ_SCALE (default 1).

#include "check.hh"
#include "expr_ast.hh"

#include <bit>
#include <cstdint>
#include <cstdlib>
#include <random>

using Calc = calc::Calculator<double>;
using calc::ErrorCode;

namespace {
  int scale() {
    char const * s = std::getenv( "CALC_FUZZ_SCALE" );
    int const    v = s ? std::atoi( s ) : 1;
    return v > 0 ? v : 1;
  }
  int g_reported = 0; // limit the output on failure
  void fail_once( std::string const & what, std::string const & detail ) {
    if ( g_reported++ < 20 ) t::report( false, what, detail, std::source_location::current() );
    else t::report( false, "(more failures suppressed)", {}, std::source_location::current() );
  }
} // namespace

TEST( fuzz, differential_against_reference_model ) {
  std::mt19937 rng( 20261224 );
  ref::Generator gen{ rng };
  int const      n = 4000 * scale();
  int            compared = 0, errors = 0;
  for ( int it = 0; it < n; ++it ) {
    ref::Vars vars{ { "x", 0 }, { "y", 0 }, { "z", 0 } };
    for ( auto & [k, v] : vars ) v = rng() % 4 == 0 ? 0.0 : std::uniform_real_distribution<double>( -5, 5 )( rng );
    ref::P const tree = gen( 1 + static_cast<int>( rng() % 5 ) );

    bool        ref_fail = false;
    ErrorCode   ref_code = ErrorCode::NoError;
    double      ref_val  = 0;
    try {
      ref_val = ref::eval( tree, vars );
    } catch ( ref::Fail const & f ) {
      ref_fail = true;
      ref_code = f.code;
    }

    for ( int mode = 0; mode < 2; ++mode ) {
      ref::Printer const pr{ mode == 0, rng() % 2 ? &rng : nullptr };
      std::string const  text = pr( tree );
      Calc               c;
      for ( auto const & [k, v] : vars ) c.set( k, v );
      bool const failed = c.parse( text );
      ++compared;
      if ( ref_fail ) {
        ++errors;
        if ( !failed || c.error_code() != ref_code )
          fail_once( "differential: " + text,
                     "reference error " + t::show( ref_code ) + ", calc " + ( failed ? c.error_message() : t::show( c.get_value() ) ) );
      } else if ( failed || !t::same( c.get_value(), ref_val ) ) {
        fail_once( "differential: " + text,
                   "reference " + t::show( ref_val ) + ", calc " + ( failed ? c.error_message() : t::show( c.get_value() ) ) );
      } else {
        t::report( true, "", {}, std::source_location::current() );
      }
    }
  }
  CHECK( compared == 2 * n );
  CHECK( errors > 0 ); // the generator does exercise the error paths
}

TEST( fuzz, random_bytes_never_crash ) {
  std::mt19937       rng( 1 );
  std::string const  alphabet = "0123456789.eE+-*/%^()[],;=<>!&|#\\ \t\n\r_@xyzKfif\"abc";
  int const          n        = 20000 * scale();
  Calc               c;
  c.parse( "f(x) = x + 1; K1 = 2; i = 1" );
  for ( int it = 0; it < n; ++it ) {
    std::string s;
    std::size_t const len = rng() % 40;
    for ( std::size_t k = 0; k < len; ++k )
      s += ( rng() % 8 == 0 ) ? static_cast<char>( rng() % 256 ) : alphabet[rng() % alphabet.size()];
    try {
      bool const failed = c.parse( s );
      if ( failed ) {
        std::ostringstream os;
        c.report_error( os );
        if ( c.error_position() > s.size() ) fail_once( "position beyond input", s );
        if ( c.error_message().empty() ) fail_once( "empty message", s );
      }
      (void) c.eval( s );
    } catch ( calc::Error const & ) {
    } catch ( std::exception const & e ) {
      fail_once( "unexpected exception for input: " + s, e.what() );
    }
    // the calculator stays usable; the guard flags are released
    if ( it % 97 == 0 && ( c.parse( "1+1" ) || c.get_value() != 2 ) ) fail_once( "unusable after: " + s, c.error_message() );
  }
  CHECK_EQ( c.eval( "2*3" ), 6.0 );
}

TEST( fuzz, mutated_valid_inputs ) {
  std::mt19937   rng( 2 );
  ref::Generator gen{ rng };
  int const      n = 5000 * scale();
  for ( int it = 0; it < n; ++it ) {
    std::string s = ref::Printer{ true, nullptr }( gen( 4 ) );
    int const   mutations = 1 + static_cast<int>( rng() % 3 );
    for ( int m = 0; m < mutations && !s.empty(); ++m ) {
      std::size_t const p = rng() % s.size();
      switch ( rng() % 4 ) {
        case 0: s.erase( p, 1 ); break;
        case 1: {
          static constexpr std::string_view punct{ "()[],=;+-*^!<>&|#\\\n" };
          s.insert( p, 1, punct[rng() % punct.size()] );
          break;
        }
        case 2: s[p] = static_cast<char>( rng() % 128 ); break;
        default: s.insert( p, s.substr( 0, rng() % ( s.size() + 1 ) ) ); break; // duplicate a prefix
      }
    }
    Calc c;
    c.set( "x", 1 );
    c.set( "y", 2 );
    c.set( "z", 3 );
    try {
      c.parse( s );
      std::ostringstream os;
      c.report_error( os );
    } catch ( std::exception const & e ) {
      fail_once( "exception escaped parse(): " + s, e.what() );
    }
  }
  CHECK( true );
}

TEST( fuzz, random_files_with_definitions_and_includes ) {
  std::mt19937 rng( 3 );
  char const * const pieces[] = { "f(x) = ", "g(a, b) = ", "x", "a*b", "+", "-", "1", "2.5", "(", ")", "f(", "g(",
                                  ",", "if(", "K[", "]", "i", "=", "\\", "\n", "# c", "include \"", "\"", " ", ";",
                                  "&&", "||", "<", "!", "sum(", "max(" };
  int const n = 3000 * scale();
  for ( int it = 0; it < n; ++it ) {
    std::string text;
    int const   len = static_cast<int>( rng() % 30 );
    for ( int k = 0; k < len; ++k ) text += pieces[rng() % ( sizeof( pieces ) / sizeof( *pieces ) )];
    Calc               c;
    std::istringstream in( text );
    try {
      std::size_t const nerr = c.parse_stream( in, false, std::cerr, "fuzz.calc" );
      if ( nerr != c.diagnostics().size() ) fail_once( "error count differs from diagnostics: " + text, "" );
      for ( auto const & d : c.diagnostics() )
        if ( d.line == 0 || d.column == 0 || d.message.empty() ) fail_once( "bad diagnostic: " + text, d.message );
      std::ostringstream saved;
      c.save( saved );
      Calc               r;
      std::istringstream back( saved.str() );
      if ( r.parse_stream( back ) != 0 )
        fail_once( "saved state does not read back:\n" + saved.str(), r.diagnostics().empty() ? "" : r.diagnostics()[0].message );
    } catch ( std::exception const & e ) {
      fail_once( "exception escaped parse_stream(): " + text, e.what() );
    }
  }
  CHECK( true );
}

TEST( fuzz, save_round_trip_random_values ) {
  std::mt19937_64 rng( 4 );
  int const       n = 200 * scale();
  for ( int it = 0; it < n; ++it ) {
    Calc c;
    for ( int k = 0; k < 50; ++k ) {
      double v;
      do v = std::bit_cast<double>( static_cast<std::uint64_t>( rng() ) );
      while ( !std::isfinite( v ) );
      c.set( "v" + std::to_string( k ), v );
      c.set( "i", static_cast<double>( static_cast<int>( rng() % 1000 ) ) );
      c.parse( "W[i] = v" + std::to_string( k ) );
    }
    std::ostringstream os;
    c.save( os );
    Calc               r;
    std::istringstream in( os.str() );
    if ( r.parse_stream( in ) != 0 ) {
      fail_once( "random state does not read back", r.diagnostics().at( 0 ).message );
      continue;
    }
    for ( auto const & [name, v] : c.variables_map() ) {
      auto const w = r.get( name );
      if ( !w || !t::same( *w, v ) ) fail_once( "value differs after reload: " + name, t::show( v ) );
    }
    CHECK_EQ( r.variables_map().size(), c.variables_map().size() );
  }
}
