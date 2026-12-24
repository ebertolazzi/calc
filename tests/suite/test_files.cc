// Suite "files": parse_stream / parse_file, line continuation, include,
// diagnostics, error printing, save() and reading back.

#include "check.hh"

#include <filesystem>
#include <fstream>
#include <numbers>

namespace fs = std::filesystem;
using Calc   = calc::Calculator<double>;
using calc::ErrorCode;

namespace {
  fs::path tmp( std::string const & name ) {
    fs::path const dir{ fs::path( CALC_TEST_TMP_DIR ) / "files" };
    fs::create_directories( dir );
    return dir / name;
  }
  fs::path write( fs::path const & p, std::string const & content ) {
    fs::create_directories( p.parent_path() );
    std::ofstream os( p, std::ios::binary );
    os << content;
    return p;
  }
  std::size_t stream( Calc & c, std::string const & text, std::string const & name = "mem" ) {
    std::istringstream in( text );
    return c.parse_stream( in, false, std::cerr, name );
  }
} // namespace

TEST( files, lines_are_independent ) {
  Calc c;
  CHECK_EQ( stream( c, "a = 1\nb = $\nc = 3\nd = (\nq = 5" ), std::size_t( 2 ) );
  CHECK( c.exist( "a" ) && !c.exist( "b" ) && c.exist( "c" ) && !c.exist( "d" ) && c.exist( "q" ) );
  auto const & d{ c.diagnostics() };
  CHECK_EQ( d.size(), std::size_t( 2 ) );
  CHECK( d[0].source == "mem" && d[0].line == 2 && d[0].column == 5 && d[0].code == ErrorCode::BadPosition );
  CHECK( d[1].line == 4 && d[1].column == 6 && d[1].code == ErrorCode::UnexpectedEnd );
  CHECK_EQ( d[0].message, std::string( "unexpected token '$'" ) );
}

TEST( files, endings_and_empty_input ) {
  Calc c;
  CHECK_EQ( stream( c, "" ), std::size_t( 0 ) );
  CHECK_EQ( stream( c, "\n\n\n" ), std::size_t( 0 ) );
  CHECK_EQ( stream( c, "a = 1\r\nb = 2\r\n" ), std::size_t( 0 ) ); // CRLF
  CHECK( c.get( "a" ) == 1.0 && c.get( "b" ) == 2.0 );
  CHECK_EQ( stream( c, "z = 7" ), std::size_t( 0 ) );              // no final newline
  CHECK_EQ( c.get( "z" ), 7.0 );
  CHECK_EQ( stream( c, "   # just a comment\n\t\n" ), std::size_t( 0 ) );
  CHECK_EQ( stream( c, "y = 1; w = 2 # two statements\n" ), std::size_t( 0 ) );
  CHECK( c.exist( "w" ) );
}

TEST( files, continuation_lines ) {
  Calc c;
  CHECK_EQ( stream( c, "a = 1 + \\\n    2 + \\\n    3\nb = a" ), std::size_t( 0 ) );
  CHECK_EQ( c.get( "b" ), 6.0 );
  CHECK_EQ( stream( c, "c = 1 * \\   # comment after the backslash\n 4" ), std::size_t( 0 ) );
  CHECK_EQ( c.get( "c" ), 4.0 );
  CHECK_EQ( stream( c, "d = 5 \\" ), std::size_t( 0 ) );            // continuation at end of file
  CHECK_EQ( c.get( "d" ), 5.0 );
  CHECK_EQ( stream( c, "g(x) = x + \\\n  1\nv = g(1)" ), std::size_t( 0 ) );
  CHECK_EQ( c.get( "v" ), 2.0 );
  CHECK_EQ( c.user_functions().at( "g" ).body, std::string( "x +    1" ) );
  CHECK_EQ( stream( c, "s = 1 # a comment with a backslash \\\nt = 2" ), std::size_t( 0 ) ); // inside a comment: no continuation
  CHECK( c.exist( "t" ) );

  // diagnostics refer to the physical line of the error
  CHECK_EQ( stream( c, "x = 1\ny = 1 + \\\n  2 + \\\n  $\nw = 3" ), std::size_t( 1 ) );
  CHECK_EQ( c.diagnostics().at( 0 ).line, std::size_t( 4 ) );
  CHECK_EQ( c.diagnostics().at( 0 ).column, std::size_t( 3 ) );
  CHECK( c.exist( "w" ) );
}

TEST( files, show_err_output ) {
  Calc               c;
  std::istringstream in( "a = 1\nb = foo\n" );
  std::ostringstream log;
  CHECK_EQ( c.parse_stream( in, true, log, "input.calc" ), std::size_t( 1 ) );
  CHECK_EQ( log.str(), std::string( "in file 'input.calc' on line 2 found an error\n"
                                    "unknown variable or function 'foo'\n"
                                    "\t: b = foo\n"
                                    "\t: ----^\n" ) );
  std::ostringstream d;
  d << c.diagnostics().at( 0 );
  CHECK_EQ( d.str(), std::string( "input.calc:2:5: error: unknown variable or function 'foo'" ) );
}

TEST( files, parse_file_basics ) {
  auto const p{ write( tmp( "basic.calc" ), "# header\nrho = 1.2\nU = 3 # m/s\nq = rho*U^2/2\n" ) };
  Calc       c;
  CHECK( !c.parse_file( p ) );
  CHECK_EQ( c.get( "q" ), 1.2 * 9 / 2 );
  CHECK( c.diagnostics().empty() );

  auto const bad{ write( tmp( "bad.calc" ), "a = 1\nb = (\n" ) };
  CHECK( c.parse_file( bad ) );
  CHECK_EQ( c.diagnostics().at( 0 ).source, bad.string() );

  CHECK( c.parse_file( tmp( "missing.calc" ) ) );
  CHECK_EQ( c.diagnostics().size(), std::size_t( 1 ) );
  CHECK_EQ( c.diagnostics()[0].message, "cannot include '" + tmp( "missing.calc" ).string() + "': cannot open file" );
  CHECK( c.parse_file( fs::path( CALC_TEST_TMP_DIR ) ) ); // a directory is not a readable file
}

TEST( files, include_basic_relative_absolute ) {
  write( tmp( "inc/a.calc" ), "include \"sub/b.calc\"\nafter_b = b_value + 1\n" );
  write( tmp( "inc/sub/b.calc" ), "b_value = 10\ninclude \"c.calc\"   # relative to sub/\n" );
  write( tmp( "inc/sub/c.calc" ), "c_value = 20\n" );
  auto const abs_target{ write( tmp( "inc/abs.calc" ), "abs_value = 30\n" ) };
  auto const main{ write( tmp( "inc/main.calc" ),
                          "include \"a.calc\"\ninclude \"" + fs::absolute( abs_target ).string() + "\"\nm = 1\n" ) };
  Calc c;
  CHECK( !c.parse_file( main ) );
  CHECK_EQ( c.get( "b_value" ), 10.0 );
  CHECK_EQ( c.get( "c_value" ), 20.0 );
  CHECK_EQ( c.get( "after_b" ), 11.0 );
  CHECK_EQ( c.get( "abs_value" ), 30.0 );
  CHECK_EQ( c.get( "m" ), 1.0 );
  CHECK( c.diagnostics().empty() );

  // the same file may be included twice (not a cycle)
  auto const twice{ write( tmp( "inc/twice.calc" ), "include \"sub/c.calc\"\ninclude \"sub/c.calc\"\n" ) };
  CHECK( !c.parse_file( twice ) );

  // parse_stream: relative to the directory of the source name
  std::istringstream in( "include \"sub/c.calc\"\n" );
  Calc               s;
  CHECK_EQ( s.parse_stream( in, false, std::cerr, tmp( "inc/virtual.calc" ).string() ), std::size_t( 0 ) );
  CHECK_EQ( s.get( "c_value" ), 20.0 );
}

TEST( files, include_errors ) {
  auto const self{ write( tmp( "cyc/self.calc" ), "s1 = 1\ninclude \"self.calc\"\ns2 = 2\n" ) };
  Calc       c;
  CHECK( c.parse_file( self ) );
  CHECK( c.exist( "s1" ) && c.exist( "s2" ) );
  CHECK_EQ( c.diagnostics().size(), std::size_t( 1 ) );
  CHECK_EQ( c.diagnostics()[0].message, std::string( "cannot include 'self.calc': recursive include" ) );
  CHECK_EQ( c.diagnostics()[0].line, std::size_t( 2 ) );
  CHECK_EQ( c.diagnostics()[0].column, std::size_t( 9 ) );

  write( tmp( "cyc/x.calc" ), "include \"y.calc\"\n" );
  write( tmp( "cyc/y.calc" ), "y_read = 1\ninclude \"x.calc\"\n" );
  CHECK( c.parse_file( tmp( "cyc/x.calc" ) ) );
  CHECK_EQ( c.diagnostics().size(), std::size_t( 1 ) );
  CHECK_EQ( c.diagnostics()[0].source, tmp( "cyc/y.calc" ).string() ); // reported in the included file
  CHECK( c.exist( "y_read" ) );

  auto const errs{ write( tmp( "cyc/errs.calc" ), "include \"nope.calc\"\n"
                                                  "include \"\"\n"
                                                  "include \"unterminated\n"
                                                  "include \"ok.calc\" trailing\n"
                                                  "include path/without/quotes.calc\n"
                                                  "include = 3\n"
                                                  "includes = 4\n"
                                                  "include2 = 5\n"
                                                  "include + 1\n"
                                                  "  include \"ok.calc\"  # indented, with comment\n" ) };
  write( tmp( "cyc/ok.calc" ), "ok_read = 1\n" );
  CHECK( c.parse_file( errs ) );
  auto const & d{ c.diagnostics() };
  CHECK_EQ( d.size(), std::size_t( 5 ) );
  for ( auto const & x : d ) CHECK_EQ( x.code, ErrorCode::IncludeError );
  CHECK( d.size() == 5 && d[0].message == "cannot include 'nope.calc': file not found" );
  CHECK( d.size() == 5 && d[1].message.find( "expected: include \"file\"" ) != std::string::npos );
  CHECK( d.size() == 5 && d[4].line == 5 );
  CHECK( c.get( "include" ) == 3.0 && c.get( "includes" ) == 4.0 && c.get( "include2" ) == 5.0 );
  CHECK( c.exist( "ok_read" ) );

  // include is a directive of files only
  Calc p;
  CHECK_CODE( p, "include \"ok.calc\"", ErrorCode::UnknownVariable );
}

TEST( files, include_depth_limit ) {
  int const n{ 40 };
  for ( int k = 0; k < n; ++k )
    write( tmp( "chain/f" + std::to_string( k ) + ".calc" ),
           "v" + std::to_string( k ) + " = " + std::to_string( k ) + "\ninclude \"f" + std::to_string( k + 1 ) + ".calc\"\n" );
  write( tmp( "chain/f" + std::to_string( n ) + ".calc" ), "last = 1\n" );
  Calc c;
  CHECK( c.parse_file( tmp( "chain/f0.calc" ) ) );
  int const depth{ static_cast<int>( Calc::max_include_depth ) };
  CHECK( c.exist( "v" + std::to_string( depth - 1 ) ) );
  CHECK( !c.exist( "v" + std::to_string( depth ) ) );
  CHECK( !c.exist( "last" ) );
  CHECK_EQ( c.diagnostics().size(), std::size_t( 1 ) );
  CHECK_EQ( c.diagnostics().at( 0 ).message,
            "cannot include 'f" + std::to_string( depth ) + ".calc': includes nested too deeply" );
}

TEST( files, road_example ) {
  Calc c;
  CHECK( !c.parse_file( CALC_TEST_DATA_DIR "/road.calc" ) );
  CHECK_EQ( c.get( "number_of_segments" ), 4.0 );
  double const L[] = { 100, 100 * std::numbers::pi, 90, 10 };
  double const K[] = { 0, 0.01, 0, 0 };
  for ( int i = 1; i <= 4; ++i ) {
    c.set( "i", i );
    CHECK_EQ( c.get( "L@i" ), L[i - 1] );
    CHECK_EQ( c.eval( "K[i]" ), K[i - 1] );
    CHECK_EQ( c.eval( "W[i]" ), 6.0 );
  }
}

TEST( files, save_and_read_back ) {
  Calc c;
  c.parse( "a = 0.1 + 0.2; b = -0.0; tiny = 5e-324; big = 1.7976931348623157e308; neg = -3.5" );
  c.parse( "i = -1; N[i] = 4; M[1.5] = 2; K[2] = 8" );
  c.parse( "f(x, y) = x*y + a; g() = 42; h(x) = if(x > 0, x, -x)" );
  c.set( "inf_v", std::numeric_limits<double>::infinity() );
  c.set( "nan_v", std::numeric_limits<double>::quiet_NaN() );
  c.set_constant( "cst", 7 );
  c.make_variable( "e" );
  c.set( "e", 0.5 );
  std::istringstream multi( "long_fn(x) = x + \\\n 1 # note\n" );
  c.parse_stream( multi );

  std::ostringstream os;
  c.save( os );
  std::string const text{ os.str() };
  CHECK( text.find( "# not readable: N-1 = 4\n" ) != std::string::npos );
  CHECK( text.find( "# not readable: M1.5 = 2\n" ) != std::string::npos );
  CHECK( text.find( "# not readable: inf_v = inf\n" ) != std::string::npos );
  CHECK( text.find( "# not readable: nan_v = nan\n" ) != std::string::npos );
  CHECK( text.find( "# not readable: e = 0.5\n" ) != std::string::npos );
  CHECK( text.find( "cst" ) == std::string::npos );
  CHECK( text.find( "\npi" ) == std::string::npos );
  CHECK( text.find( "long_fn(x) = x +   1\n" ) != std::string::npos );

  // read back into a fresh calculator, exactly
  auto const file{ tmp( "saved.calc" ) };
  CHECK( c.save( file ) );
  Calc r;
  CHECK( !r.parse_file( file ) );
  CHECK( r.diagnostics().empty() );
  for ( char const * name : { "a", "b", "tiny", "big", "neg", "i", "K2" } ) {
    t::report( r.get( name ).has_value() && t::same( *r.get( name ), *c.get( name ) ), name, "differs after reload",
               std::source_location::current() );
  }
  CHECK_EQ( r.eval( "f(2, 3)" ), c.eval( "f(2, 3)" ) );
  CHECK_EQ( r.eval( "g()" ), 42.0 );
  CHECK_EQ( r.eval( "h(-4)" ), 4.0 );
  CHECK_EQ( r.eval( "long_fn(1)" ), 2.0 );
  CHECK( !r.exist( "N-1" ) && !r.exist( "inf_v" ) );

  // saving the reloaded state gives the same text
  std::ostringstream again;
  r.save( again );
  std::string expected_again;
  std::istringstream lines( text );
  for ( std::string l; std::getline( lines, l ); )
    if ( !l.starts_with( "# not readable" ) ) expected_again += l + "\n";
  CHECK_EQ( again.str(), expected_again );
}
