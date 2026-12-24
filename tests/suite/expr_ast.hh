// Reference model of the calc language, independent of calc.hh:
// expression trees, an evaluator following the documented semantics, and a
// printer that writes either fully parenthesized text or text with only the
// parentheses required by the documented precedence and associativity.
// Used by the precedence tests and by the differential fuzzer.

#ifndef CALC_TEST_EXPR_AST_HH
#define CALC_TEST_EXPR_AST_HH

#include "calc.hh"

#include <charconv>
#include <cmath>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace ref {

  enum class Kind { Num, Var, Neg, Pos, Not, Bin, Call, If };
  enum class Op { Or, And, Eq, Ne, Lt, Le, Gt, Ge, Add, Sub, Mul, Div, Mod, Pow };

  struct Node;
  using P = std::shared_ptr<Node>;

  struct Node {
    Kind           kind{ Kind::Num };
    Op             op{ Op::Add };
    double         num{ 0 };
    std::string    name;      // variable or function name
    std::vector<P> kids;
    bool           star_pow{ false }; // print ^ as **
  };

  // documented precedence levels (higher binds tighter)
  inline int prec( Op op ) {
    switch ( op ) {
      case Op::Or:  return 3;
      case Op::And: return 4;
      case Op::Eq: case Op::Ne: return 5;
      case Op::Lt: case Op::Le: case Op::Gt: case Op::Ge: return 6;
      case Op::Add: case Op::Sub: return 7;
      case Op::Mul: case Op::Div: case Op::Mod: return 8;
      case Op::Pow: return 9;
    }
    return 0;
  }
  inline int prec( Node const & n ) {
    switch ( n.kind ) {
      case Kind::Bin: return prec( n.op );
      case Kind::Neg: case Kind::Pos: case Kind::Not: return 10;
      default: return 11;
    }
  }
  inline char const * text( Op op ) {
    switch ( op ) {
      case Op::Or: return "||";  case Op::And: return "&&";
      case Op::Eq: return "==";  case Op::Ne: return "!=";
      case Op::Lt: return "<";   case Op::Le: return "<=";
      case Op::Gt: return ">";   case Op::Ge: return ">=";
      case Op::Add: return "+";  case Op::Sub: return "-";
      case Op::Mul: return "*";  case Op::Div: return "/";
      case Op::Mod: return "%";  case Op::Pow: return "^";
    }
    return "?";
  }

  inline P num( double v ) { auto n = std::make_shared<Node>(); n->kind = Kind::Num; n->num = v; return n; }
  inline P var( std::string s ) { auto n = std::make_shared<Node>(); n->kind = Kind::Var; n->name = std::move( s ); return n; }
  inline P un( Kind k, P a ) { auto n = std::make_shared<Node>(); n->kind = k; n->kids = { std::move( a ) }; return n; }
  inline P bin( Op op, P a, P b ) {
    auto n = std::make_shared<Node>(); n->kind = Kind::Bin; n->op = op; n->kids = { std::move( a ), std::move( b ) }; return n;
  }
  inline P call( std::string f, std::vector<P> args ) {
    auto n = std::make_shared<Node>(); n->kind = Kind::Call; n->name = std::move( f ); n->kids = std::move( args ); return n;
  }
  inline P iff( P c, P a, P b ) {
    auto n = std::make_shared<Node>(); n->kind = Kind::If; n->kids = { std::move( c ), std::move( a ), std::move( b ) }; return n;
  }

  /*------------------------------------------------------------------------*/

  struct Fail {
    calc::ErrorCode code;
  };

  inline bool truthy( double v ) { return !( v == 0 ); }

  using Vars = std::map<std::string, double>;

  inline double eval( P const & n, Vars const & vars ) {
    switch ( n->kind ) {
      case Kind::Num: return n->num;
      case Kind::Var: return vars.at( n->name );
      case Kind::Neg: return -eval( n->kids[0], vars );
      case Kind::Pos: return eval( n->kids[0], vars );
      case Kind::Not: return truthy( eval( n->kids[0], vars ) ) ? 0.0 : 1.0;
      case Kind::If: {
        double const c = eval( n->kids[0], vars );
        return truthy( c ) ? eval( n->kids[1], vars ) : eval( n->kids[2], vars );
      }
      case Kind::Bin: {
        double const l = eval( n->kids[0], vars );
        if ( n->op == Op::Or ) return truthy( l ) ? 1.0 : ( truthy( eval( n->kids[1], vars ) ) ? 1.0 : 0.0 );
        if ( n->op == Op::And ) return !truthy( l ) ? 0.0 : ( truthy( eval( n->kids[1], vars ) ) ? 1.0 : 0.0 );
        double const r = eval( n->kids[1], vars );
        switch ( n->op ) {
          case Op::Eq: return l == r ? 1.0 : 0.0;
          case Op::Ne: return l == r ? 0.0 : 1.0;
          case Op::Lt: return l < r ? 1.0 : 0.0;
          case Op::Le: return l <= r ? 1.0 : 0.0;
          case Op::Gt: return l > r ? 1.0 : 0.0;
          case Op::Ge: return l >= r ? 1.0 : 0.0;
          case Op::Add: return l + r;
          case Op::Sub: return l - r;
          case Op::Mul: return l * r;
          case Op::Div: if ( r == 0 ) throw Fail{ calc::ErrorCode::DivideByZero }; return l / r;
          case Op::Mod: if ( r == 0 ) throw Fail{ calc::ErrorCode::DivideByZero }; return std::fmod( l, r );
          case Op::Pow: return std::pow( l, r );
          default: break;
        }
        return 0;
      }
      case Kind::Call: {
        std::vector<double> a;
        for ( auto const & k : n->kids ) a.push_back( eval( k, vars ) );
        std::string const & f = n->name;
        if ( f == "sin" ) return std::sin( a[0] );
        if ( f == "cos" ) return std::cos( a[0] );
        if ( f == "exp" ) return std::exp( a[0] );
        if ( f == "sqrt" ) return std::sqrt( a[0] );
        if ( f == "atan" ) return std::atan( a[0] );
        if ( f == "floor" ) return std::floor( a[0] );
        if ( f == "abs" ) return a[0] > 0 ? a[0] : -a[0];
        if ( f == "atan2" ) return std::atan2( a[0], a[1] );
        if ( f == "pow" ) return std::pow( a[0], a[1] );
        if ( f == "hypot" ) return std::hypot( a[0], a[1] );
        if ( f == "fmod" ) return std::fmod( a[0], a[1] );
        if ( f == "max" || f == "min" ) {
          bool const mx = f == "max";
          if ( a.size() == 2 ) return mx ? ( a[0] > a[1] ? a[0] : a[1] ) : ( a[0] < a[1] ? a[0] : a[1] );
          double r = a[0];
          for ( std::size_t i = 1; i < a.size(); ++i ) r = mx ? ( a[i] > r ? a[i] : r ) : ( a[i] < r ? a[i] : r );
          return r;
        }
        if ( f == "sum" || f == "mean" ) {
          double r = 0;
          for ( double x : a ) r = r + x;
          return f == "sum" ? r : r / static_cast<double>( a.size() );
        }
        if ( f == "clamp" ) {
          if ( a[2] < a[1] ) throw Fail{ calc::ErrorCode::FunctionError };
          return a[0] < a[1] ? a[1] : ( a[2] < a[0] ? a[2] : a[0] );
        }
        throw Fail{ calc::ErrorCode::UnknownVariable };
      }
    }
    return 0;
  }

  /*------------------------------------------------------------------------*/

  inline std::string fmt( double v ) {
    char buf[64];
    auto r = std::to_chars( buf, buf + sizeof( buf ), v );
    return std::string( buf, r.ptr );
  }

  struct Printer {
    bool         minimal{ true };  // only required parentheses
    std::mt19937 * rng{ nullptr }; // random blanks when not null

    std::string sp() const {
      if ( rng == nullptr ) return "";
      unsigned const r = ( *rng )() % 6;
      return r == 0 ? " " : r == 1 ? "\t" : r == 2 ? "  " : "";
    }

    std::string operator()( P const & n, int need = 0 ) const {
      std::string s;
      int const   p = prec( *n );
      switch ( n->kind ) {
        case Kind::Num: s = fmt( n->num ); break;
        case Kind::Var: s = n->name; break;
        case Kind::Neg: s = "-" + sp() + ( *this )( n->kids[0], minimal ? 10 : 11 ); break;
        case Kind::Pos: s = "+" + sp() + ( *this )( n->kids[0], minimal ? 10 : 11 ); break;
        case Kind::Not: s = "!" + sp() + ( *this )( n->kids[0], minimal ? 10 : 11 ); break;
        case Kind::Bin: {
          bool const right_assoc = n->op == Op::Pow;
          int const  ln = minimal ? ( right_assoc ? p + 1 : p ) : 11;
          int const  rn = minimal ? ( right_assoc ? p : p + 1 ) : 11;
          std::string const o = n->op == Op::Pow && n->star_pow ? "**" : text( n->op );
          s = ( *this )( n->kids[0], ln ) + sp() + o + sp() + ( *this )( n->kids[1], rn );
          break;
        }
        case Kind::Call: {
          s = n->name + "(";
          for ( std::size_t i = 0; i < n->kids.size(); ++i ) s += ( i ? "," + sp() : "" ) + ( *this )( n->kids[i], 0 );
          s += ")";
          break;
        }
        case Kind::If:
          s = "if(" + ( *this )( n->kids[0], 0 ) + "," + sp() + ( *this )( n->kids[1], 0 ) + "," + sp() +
              ( *this )( n->kids[2], 0 ) + ")";
          break;
      }
      return p < need ? "(" + sp() + s + sp() + ")" : s;
    }
  };

  /*------------------------------------------------------------------------*/

  // Random expression trees over the variables x, y, z.
  struct Generator {
    std::mt19937 & rng;

    int    pick( int n ) { return static_cast<int>( rng() % static_cast<unsigned>( n ) ); }
    double literal() {
      switch ( pick( 5 ) ) {
        case 0: return pick( 10 );
        case 1: return pick( 1000 ) / 8.0;
        case 2: return std::uniform_real_distribution<double>( 0, 10 )( rng );
        case 3: return std::ldexp( std::uniform_real_distribution<double>( 0.5, 1 )( rng ), pick( 40 ) - 20 );
        default: return 0;
      }
    }

    P leaf() {
      if ( pick( 2 ) == 0 ) return num( literal() );
      static char const * const names[] = { "x", "y", "z" };
      return var( names[pick( 3 )] );
    }

    P operator()( int depth ) {
      if ( depth <= 0 || pick( 5 ) == 0 ) return leaf();
      int const r = pick( 20 );
      if ( r < 2 ) return un( r == 0 ? Kind::Neg : ( pick( 2 ) ? Kind::Pos : Kind::Not ), ( *this )( depth - 1 ) );
      if ( r < 14 ) {
        static Op const ops[] = { Op::Or, Op::And, Op::Eq, Op::Ne, Op::Lt, Op::Le, Op::Gt, Op::Ge,
                                  Op::Add, Op::Sub, Op::Mul, Op::Div, Op::Mod, Op::Pow };
        P b = bin( ops[pick( 14 )], ( *this )( depth - 1 ), ( *this )( depth - 1 ) );
        b->star_pow = pick( 2 ) == 0;
        return b;
      }
      if ( r < 15 ) return iff( ( *this )( depth - 1 ), ( *this )( depth - 1 ), ( *this )( depth - 1 ) );
      static char const * const f1[] = { "sin", "cos", "exp", "sqrt", "atan", "floor", "abs" };
      static char const * const f2[] = { "atan2", "pow", "hypot", "fmod", "max", "min" };
      static char const * const fn[] = { "max", "min", "sum", "mean" };
      switch ( pick( 4 ) ) {
        case 0: return call( f1[pick( 7 )], { ( *this )( depth - 1 ) } );
        case 1: return call( f2[pick( 6 )], { ( *this )( depth - 1 ), ( *this )( depth - 1 ) } );
        case 2: {
          std::vector<P> a;
          int const      n = 1 + pick( 4 );
          for ( int i = 0; i < n; ++i ) a.push_back( ( *this )( depth - 1 ) );
          return call( fn[pick( 4 )], std::move( a ) );
        }
        default:
          return call( "clamp", { ( *this )( depth - 1 ), ( *this )( depth - 1 ), ( *this )( depth - 1 ) } );
      }
    }
  };

} // namespace ref

#endif
