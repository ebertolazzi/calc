/*--------------------------------------------------------------------------*\
 |                                                                          |
 |  Calculator — a run-time evaluator for simple symbolic expressions.      |
 |                                                                          |
 |  SPDX-License-Identifier: BSD-2-Clause  (see license.txt)                |
 |                                                                          |
 |  Copyright (C) 1999-2026                                                 |
 |                                                                          |
 |      Enrico Bertolazzi                                                   |
 |      Dipartimento di Ingegneria Industriale                              |
 |      Università degli Studi di Trento                                    |
 |      https://e.bertolazzi.dii.unitn.it                                   |
 |                                                                          |
 |  Inspired by the "Expression Evaluator" of Mark Morley (c) 1992.         |
 |                                                                          |
\*--------------------------------------------------------------------------*/

/*!
 * \file calc.hh
 * \brief Header-only C++20 expression evaluator (`calc::Calculator`).
 *
 * The whole library is this single header: include it and use
 * `calc::Calculator<double>`. No library has to be linked.
 */

#ifndef CALC_HH
#define CALC_HH

#include <algorithm>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <istream>
#include <limits>
#include <locale>
#include <map>
#include <numbers>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

//! Major version of the library.
#define CALC_VERSION_MAJOR 6
//! Minor version of the library.
#define CALC_VERSION_MINOR 0
//! Patch version of the library.
#define CALC_VERSION_PATCH 0

/*!
 * \brief Everything provided by the library lives in this namespace.
 */
namespace calc {

  //! Library version as a string, `"MAJOR.MINOR.PATCH"`.
  inline constexpr std::string_view version{ "6.0.0" };

  /*!
   * \brief Kind of error detected while parsing or evaluating an expression.
   */
  enum class ErrorCode {
    NoError,              //!< no error
    DivideByZero,         //!< the right operand of `/` or `%` is zero
    ExpectedOpenPar,      //!< a function name is not followed by `(`
    ExpectedClosePar,     //!< a `)` is missing
    ExpectedComma,        //!< a `,` between function arguments is missing
    ExpectedCloseBracket, //!< a `]` is missing
    UnknownVariable,      //!< an identifier is neither a variable nor a function
    BadPosition,          //!< a token appears where it is not allowed
    UnexpectedEnd,        //!< the expression ends where an operand is required
    ExpectedSeparator,    //!< two expressions are not separated by `;` or a newline
    InvalidNumber,        //!< a numeric literal is malformed or out of range
    NestingTooDeep,       //!< nesting deeper than `Calculator::max_depth`
    WrongArgumentCount,   //!< a function is called with a wrong number of arguments
    AssignToConstant,     //!< assignment to a protected constant
    IncludeError,         //!< an `include` directive failed
    FunctionError,        //!< a function threw an exception or failed
    UnknownError          //!< any other failure
  };

  /*!
   * \brief Short, human readable name of an error code.
   */
  [[nodiscard]] constexpr std::string_view
  to_string( ErrorCode code ) noexcept {
    switch ( code ) {
      case ErrorCode::NoError:              return "no error";
      case ErrorCode::DivideByZero:         return "division by zero";
      case ErrorCode::ExpectedOpenPar:      return "expected '('";
      case ErrorCode::ExpectedClosePar:     return "expected ')'";
      case ErrorCode::ExpectedComma:        return "expected ','";
      case ErrorCode::ExpectedCloseBracket: return "expected ']'";
      case ErrorCode::UnknownVariable:      return "unknown variable or function";
      case ErrorCode::BadPosition:          return "unexpected token";
      case ErrorCode::UnexpectedEnd:        return "unexpected end of expression";
      case ErrorCode::ExpectedSeparator:    return "expected ';', newline or end of input";
      case ErrorCode::InvalidNumber:        return "invalid number";
      case ErrorCode::NestingTooDeep:       return "expression nested too deeply";
      case ErrorCode::WrongArgumentCount:   return "wrong number of arguments for";
      case ErrorCode::AssignToConstant:     return "cannot assign to constant";
      case ErrorCode::IncludeError:         return "cannot include";
      case ErrorCode::FunctionError:        return "error in function evaluation";
      case ErrorCode::UnknownError:         return "unknown error";
    }
    return "unknown error";
  }

  namespace detail {

    inline std::string
    make_message( ErrorCode code, std::string_view token, std::string_view detail ) {
      std::string msg{ to_string( code ) };
      auto quote = [&msg]( std::string_view prefix, std::string_view what ) {
        msg += prefix;
        msg += '\'';
        msg += what;
        msg += '\'';
      };
      switch ( code ) {
        case ErrorCode::NoError:
        case ErrorCode::DivideByZero:
        case ErrorCode::UnexpectedEnd:
        case ErrorCode::NestingTooDeep:
          break;
        case ErrorCode::ExpectedOpenPar:
        case ErrorCode::ExpectedClosePar:
        case ErrorCode::ExpectedComma:
        case ErrorCode::ExpectedCloseBracket:
        case ErrorCode::ExpectedSeparator:
          quote( " but found ", token );
          break;
        case ErrorCode::UnknownVariable:
        case ErrorCode::BadPosition:
        case ErrorCode::InvalidNumber:
        case ErrorCode::WrongArgumentCount:
        case ErrorCode::AssignToConstant:
        case ErrorCode::IncludeError:
        case ErrorCode::FunctionError:
          quote( " ", token );
          break;
        case ErrorCode::UnknownError:
          if ( !token.empty() ) quote( " near ", token );
          break;
      }
      if ( !detail.empty() ) {
        msg += ": ";
        msg += detail;
      }
      return msg;
    }

    // Locale independent ASCII classification (no UB on negative chars).
    [[nodiscard]] constexpr bool is_digit( char c ) noexcept { return c >= '0' && c <= '9'; }
    [[nodiscard]] constexpr bool is_alpha( char c ) noexcept {
      return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' );
    }
    [[nodiscard]] constexpr bool is_ident( char c ) noexcept {
      return is_alpha( c ) || is_digit( c ) || c == '_' || c == '@';
    }
    // Blank characters; the newline is *not* blank, it separates expressions.
    [[nodiscard]] constexpr bool is_blank( char c ) noexcept {
      return c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f';
    }
    // A name that can be written back in an input file.
    [[nodiscard]] constexpr bool is_plain_identifier( std::string_view s ) noexcept {
      if ( s.empty() || !is_alpha( s.front() ) ) return false;
      for ( char c : s )
        if ( !( is_alpha( c ) || is_digit( c ) || c == '_' ) ) return false;
      return true;
    }

    // Text of a statement on one line: each `\ [comment] newline` becomes a blank.
    [[nodiscard]] inline std::string join_continued( std::string_view s ) {
      std::string out;
      for ( std::size_t i{ 0 }; i < s.size(); ++i ) {
        if ( s[i] == '\\' ) {
          std::size_t q{ i + 1 };
          while ( q < s.size() && is_blank( s[q] ) ) ++q;
          if ( q < s.size() && s[q] == '#' )
            while ( q < s.size() && s[q] != '\n' ) ++q;
          if ( q < s.size() && s[q] == '\n' ) {
            out += ' ';
            i = q;
            continue;
          }
        }
        out += s[i];
      }
      return out;
    }

    [[nodiscard]] inline std::string_view trim( std::string_view s ) noexcept {
      while ( !s.empty() && ( is_blank( s.front() ) || s.front() == '\n' ) ) s.remove_prefix( 1 );
      while ( !s.empty() && ( is_blank( s.back() ) || s.back() == '\n' ) ) s.remove_suffix( 1 );
      return s;
    }

    // `%` uses fmod found by ordinary lookup (std::fmod) or ADL.
    using std::fmod;
    template <typename T>
    concept has_fmod = requires( T a, T b ) {
      { fmod( a, b ) } -> std::convertible_to<T>;
    };
    template <typename T>
    T call_fmod( T a, T b ) {
      return static_cast<T>( fmod( a, b ) );
    }

  } // namespace detail

  /*!
   * \brief Exception thrown by `Calculator::eval()`, `Calculator::set()`
   *        and `Calculator::require()`.
   *
   * It carries the error code, the offending token and its offset
   * (in characters) inside the parsed string.
   */
  class Error : public std::runtime_error {
    ErrorCode   m_code;
    std::string m_token;
    std::size_t m_position;
    std::string m_detail;

  public:
    //! Build an error: code, offending token, its offset, optional detail message.
    Error( ErrorCode code, std::string token, std::size_t position, std::string detail = {} )
      : std::runtime_error( detail::make_message( code, token, detail ) )
      , m_code( code )
      , m_token( std::move( token ) )
      , m_position( position )
      , m_detail( std::move( detail ) ) {}

    //! The error code.
    [[nodiscard]] ErrorCode code() const noexcept { return m_code; }
    //! The token (or name) the error refers to.
    [[nodiscard]] std::string const & token() const noexcept { return m_token; }
    //! Offset of the offending token inside the parsed string.
    [[nodiscard]] std::size_t position() const noexcept { return m_position; }
    //! Additional information (e.g. the message of an exception thrown by a user function).
    [[nodiscard]] std::string const & detail() const noexcept { return m_detail; }
  };

  /*!
   * \brief An error found while reading a file or a stream.
   *
   * Collected by `Calculator::parse_file()` and `Calculator::parse_stream()`,
   * available from `Calculator::diagnostics()`.
   */
  struct Diagnostic {
    std::string source;  //!< file (or stream) name
    std::size_t line{ 0 };   //!< line number, from 1 (0 if not applicable)
    std::size_t column{ 0 }; //!< column, from 1 (0 if not applicable)
    ErrorCode   code{ ErrorCode::NoError }; //!< kind of error
    std::string message; //!< human readable message

    //! Print as `source:line:column: error: message`.
    friend std::ostream & operator<<( std::ostream & os, Diagnostic const & d ) {
      os << d.source;
      if ( d.line > 0 ) os << ':' << d.line << ':' << d.column;
      return os << ": error: " << d.message;
    }
  };

  /*!
   * \brief Requirements on the number type handled by `Calculator`.
   *
   * Any regular, totally ordered, non integral type with the four
   * arithmetic operations, unary minus, a conversion from `int` and
   * `double`, and stream input/output (`>>`, `<<`) is accepted.
   * Integral types are rejected: their overflow is undefined behaviour.
   * The predefined functions (`sin`, `pow`, ...) are found with
   * argument dependent lookup, after `using std::sin;` etc., so a custom
   * type must provide them in its namespace. `float`, `double` and
   * `long double` satisfy everything out of the box.
   */
  template <typename T>
  concept Number =
    std::regular<T> && std::totally_ordered<T> && !std::integral<T> &&
    std::constructible_from<T, int> && std::constructible_from<T, double> &&
    requires( T a, T b, std::istream & is, std::ostream & os ) {
      { is >> a } -> std::convertible_to<std::istream &>;
      { os << a } -> std::convertible_to<std::ostream &>;
      { a + b } -> std::convertible_to<T>;
      { a - b } -> std::convertible_to<T>;
      { a * b } -> std::convertible_to<T>;
      { a / b } -> std::convertible_to<T>;
      { -a }    -> std::convertible_to<T>;
    };

  /*!
   * \brief Run-time evaluator of simple symbolic expressions.
   *
   * \tparam T the number type (default `double`).
   *
   * A `Calculator` stores variables, constants and functions.
   * Strings such as `"a = 1 + sin(pi/4); b = a^2"` are parsed and
   * evaluated immediately by `parse()` or `eval()`.
   *
   * The grammar (from lowest to highest precedence) is
   * \code{.unparsed}
   *   input      := [ statement ] { (';' | newline) [ statement ] }
   *   statement  := name '(' [ id { ',' id } ] ')' '=' statement     function definition
   *               | name { '[' statement ']' } '=' statement         assignment
   *               | or
   *   or         := and      { '||' and }
   *   and        := equality { '&&' equality }
   *   equality   := relation { ('==' | '!=') relation }
   *   relation   := sum      { ('<' | '<=' | '>' | '>=') sum }
   *   sum        := product  { ('+' | '-') product }
   *   product    := power    { ('*' | '/' | '%') power }
   *   power      := unary    [ ('^' | '**') power ]                 right associative
   *   unary      := ('+' | '-' | '!') unary | primary
   *   primary    := number | '(' statement ')'
   *               | name { '[' statement ']' }                       variable
   *               | name '(' [ statement { ',' statement } ] ')'      function call
   *               | 'if' '(' statement ',' statement ',' statement ')'
   * \endcode
   * Text from `#` to the end of the line is a comment; a `\` at the end
   * of a line continues the statement on the next line.
   *
   * The class is not thread safe: use one instance per thread
   * (instances are copyable and movable).
   */
  template <Number T = double>
  class Calculator {
  public:
    using value_type      = T;         //!< the number type
    using pointer         = T *;       //!< pointer to the number type
    using const_pointer   = T const *; //!< const pointer to the number type
    using reference       = T &;       //!< reference to the number type
    using const_reference = T const &; //!< const reference to the number type

    //! Type of a unary function: any callable `T(T)`.
    using unary_function = std::function<T( T )>;
    //! Type of a binary function: any callable `T(T,T)`.
    using binary_function = std::function<T( T, T )>;
    //! Type of a function with a variable number of arguments.
    using nary_function = std::function<T( std::span<T const> )>;

    using Func1 = unary_function;  //!< legacy name of `unary_function`
    using Func2 = binary_function; //!< legacy name of `binary_function`

    //! A function with a variable number of arguments and its accepted range.
    struct NaryFunction {
      std::size_t   min_args; //!< minimum number of arguments
      std::size_t   max_args; //!< maximum number of arguments
      nary_function function; //!< the callable
    };

    //! A function defined in the input language, `f(x, y) = body`.
    struct UserFunction {
      std::vector<std::string> params; //!< parameter names
      std::string              body;   //!< text of the body
    };

    //! Map of the unary functions (transparent comparator).
    using map_fun1 = std::map<std::string, unary_function, std::less<>>;
    //! Map of the binary functions (transparent comparator).
    using map_fun2 = std::map<std::string, binary_function, std::less<>>;
    //! Map of the functions with a variable number of arguments.
    using map_funN = std::map<std::string, NaryFunction, std::less<>>;
    //! Map of the functions defined in the input language.
    using map_user = std::map<std::string, UserFunction, std::less<>>;
    //! Map of the variables.
    using map_real = std::map<std::string, T>;

    using map_fun1_iterator       = typename map_fun1::iterator;       //!< iterator of `map_fun1`
    using map_fun1_const_iterator = typename map_fun1::const_iterator; //!< const iterator of `map_fun1`
    using map_fun2_iterator       = typename map_fun2::iterator;       //!< iterator of `map_fun2`
    using map_fun2_const_iterator = typename map_fun2::const_iterator; //!< const iterator of `map_fun2`
    using map_real_iterator       = typename map_real::iterator;       //!< iterator of `map_real`
    using map_real_const_iterator = typename map_real::const_iterator; //!< const iterator of `map_real`

    using CALCULATOR = Calculator<T>; //!< legacy alias of the class itself

    //! "No upper limit" for the number of arguments of a n-ary function.
    static constexpr std::size_t unlimited{ std::numeric_limits<std::size_t>::max() };

    /*!
     * \brief Maximum nesting of parentheses, unary signs, `^` and calls
     *        of language-defined functions.
     *
     * Deeper input is rejected with `ErrorCode::NestingTooDeep` instead of
     * overflowing the stack.
     */
    static constexpr std::size_t max_depth{ 256 };

    //! Maximum nesting of `include` directives.
    static constexpr std::size_t max_include_depth{ 32 };

  private:
    enum class Token {
      Number, Variable,
      Plus, Minus, Times, Divide, Modulo, Power,
      Less, LessEq, Greater, GreaterEq, Equal, NotEqual, And, Or, Not,
      OpenPar, ClosePar, OpenBracket, CloseBracket, Assign, Comma,
      Unrecognized, EndOfExpression, EndOfString
    };

    enum class StatementKind { Expression, Assignment, Definition };

    struct ErrorState {
      ErrorCode   code{ ErrorCode::NoError };
      std::string token;
      std::size_t position{ 0 };
      std::string detail;
    };

    struct Cursor {
      std::size_t pos;
      std::size_t token_start;
      std::size_t prev_end;
      Token       token;
      std::string token_string;
    };

    map_fun1 m_unary_fun;
    map_fun2 m_binary_fun;
    map_funN m_nary_fun;
    map_user m_user_fun;
    map_real m_variables;

    std::set<std::string, std::less<>> m_constants;

    // parameters of the language functions being evaluated (innermost last)
    using Frame = std::vector<std::pair<std::string, T>>;
    std::vector<Frame> m_frames;

    T                       m_last_evaluated{ 0 };
    ErrorState              m_error;
    std::vector<Diagnostic> m_diagnostics;

    // recursion depth, skip (non evaluating) mode, re-entrancy guard
    std::size_t m_depth{ 0 };
    std::size_t m_skip{ 0 };
    // true while parse() runs; a copy of a busy calculator is not busy
    struct BusyFlag {
      bool value{ false };
      BusyFlag() = default;
      BusyFlag( BusyFlag const & ) noexcept {}
      BusyFlag & operator=( BusyFlag const & ) noexcept { return *this; }
    } m_busy;

    // tokenizer state
    std::string m_input;
    std::size_t m_pos{ 0 };
    std::size_t m_token_start{ 0 };
    std::size_t m_prev_end{ 0 };
    Token       m_token{ Token::EndOfString };
    std::string m_token_string;

  public:
    //! Build a calculator with the predefined functions and constants.
    Calculator() { init(); }

    /*!
     * \brief (Re)install the predefined functions and the constants `pi`, `e`.
     *
     * User defined variables and functions are kept, unless they have
     * the same name of a predefined one.
     */
    void init();

    /// \name Evaluation
    ///@{

    /*!
     * \brief Parse and evaluate a string.
     *
     * The string may contain several expressions separated by `;`
     * or by newlines. Evaluation stops at the first error; assignments
     * already performed are kept.
     *
     * \param str the input string
     * \return **`true` if an error was found**, `false` on success
     *         (use `report_error()` or `error_message()` for details).
     *
     * \note A C++ function called during the evaluation must not call
     *       `parse()`, `eval()` or `parse_file()` on the same calculator:
     *       such a call throws `std::logic_error`, reported as
     *       `ErrorCode::FunctionError`.
     */
    bool parse( std::string_view str );

    /*!
     * \brief Parse and evaluate a string, throwing on error.
     * \param str the input string
     * \return the value of the last expression in `str`; if `str` contains
     *         no expression (empty, blanks, comments or only function
     *         definitions) the value of the previous evaluation
     * \throws calc::Error if a parsing or evaluation error is found
     */
    [[nodiscard]] T eval( std::string_view str );

    /*!
     * \brief Parse a stream line by line.
     *
     * Each line (joined with the following ones when it ends with `\`)
     * is parsed independently: an error does not stop the parsing of the
     * following lines. Lines of the form `include "file"` read another file,
     * relative to the directory of `source_name`. Errors are collected in
     * `diagnostics()`.
     *
     * \param in          the input stream
     * \param show_err    if `true` errors are printed on `err_stream`
     * \param err_stream  stream for the error messages
     * \param source_name name of the source used in the error messages
     * \return the number of errors
     */
    std::size_t parse_stream(
      std::istream &   in,
      bool             show_err    = false,
      std::ostream &   err_stream  = std::cerr,
      std::string_view source_name = "<stream>"
    );

    /*!
     * \brief Parse a whole file (see `parse_stream()`).
     * \param name       the name of the input file
     * \param show_err   if `true` errors are printed on `err_stream`
     * \param err_stream stream for the error messages
     * \return `true` if the file could not be opened or contains errors
     */
    bool parse_file(
      std::filesystem::path const & name,
      bool                          show_err   = false,
      std::ostream &                err_stream = std::cerr
    );

    //! Value of the last evaluated expression.
    [[nodiscard]] const_reference get_value() const noexcept { return m_last_evaluated; }

    ///@}

    /// \name Errors
    ///@{

    /*!
     * \brief Print a description of the last error, with the offending line
     *        and a marker under the offending token.
     *
     * Prints `No error found` if the last parse succeeded.
     */
    void report_error( std::ostream & s ) const;

    //! Message describing the last error (`"no error"` if none).
    [[nodiscard]] std::string error_message() const {
      return detail::make_message( m_error.code, m_error.token, m_error.detail );
    }
    //! Code of the last error.
    [[nodiscard]] ErrorCode error_code() const noexcept { return m_error.code; }
    //! Offset in the last parsed string of the token that caused the error.
    [[nodiscard]] std::size_t error_position() const noexcept { return m_error.position; }
    //! `true` if the last parse succeeded.
    [[nodiscard]] bool no_error() const noexcept { return m_error.code == ErrorCode::NoError; }

    //! Errors collected by the last `parse_file()` or `parse_stream()`.
    [[nodiscard]] std::vector<Diagnostic> const & diagnostics() const noexcept { return m_diagnostics; }

    ///@}

    /// \name Variables and constants
    ///@{

    /*!
     * \brief Set (and create if needed) a variable.
     *
     * Indexed names `base@index` are accepted (see the user guide).
     * \throws calc::Error if `index` is not a defined variable
     *         (`UnknownVariable`) or `name` is a constant (`AssignToConstant`).
     */
    void set( std::string_view name, T val );

    /*!
     * \brief Define (or redefine) a protected constant.
     *
     * Constants cannot be changed by assignments, `set()`, `drop()` or
     * `variables_merge()`. `pi` and `e` are constants.
     */
    void set_constant( std::string_view name, T val );

    //! `true` if `name` is a protected constant.
    [[nodiscard]] bool is_constant( std::string_view name ) const { return m_constants.contains( name ); }

    /*!
     * \brief Remove the protection of a constant, which becomes an
     *        ordinary variable (for instance `make_variable("e")`).
     * \return `true` if `name` was a constant
     */
    bool make_variable( std::string_view name );

    /*!
     * \brief Remove a variable (constants are not removed).
     * \return `true` if the variable existed and was removed
     */
    bool drop( std::string_view name );

    //! `true` if `name` is a defined variable or constant.
    [[nodiscard]] bool exist( std::string_view name ) const;

    /*!
     * \brief Value of a variable.
     * \param name the variable name
     * \param ok   set to `true` if the variable exists, `false` otherwise
     * \return the value of the variable, or `0` if it does not exist
     */
    T get( std::string_view name, bool & ok ) const;

    //! Value of a variable, or `std::nullopt` if it does not exist.
    [[nodiscard]] std::optional<T> get( std::string_view name ) const;

    //! Value of a variable, or `fallback` if it does not exist.
    [[nodiscard]] T get_or( std::string_view name, T fallback ) const { return get( name ).value_or( fallback ); }

    /*!
     * \brief Value of a variable that must exist.
     * \throws calc::Error (`UnknownVariable`) if it does not exist
     */
    [[nodiscard]] T require( std::string_view name ) const {
      if ( auto v = get( name ) ) return *v;
      throw Error( ErrorCode::UnknownVariable, std::string( name ), 0, "required variable is not defined" );
    }

    //! Read-only access to the variables (constants included).
    [[nodiscard]] map_real const & variables_map() const noexcept { return m_variables; }

    /*!
     * \brief Copy variables from any range of `(name, value)` pairs
     *        (for example the `variables_map()` of another calculator).
     *        Existing variables are overwritten, constants are left unchanged.
     */
    template <typename R>
    void variables_merge( R const & vars ) {
      for ( auto const & [name, value] : vars ) {
        std::string key( name );
        if ( !m_constants.contains( key ) ) m_variables.insert_or_assign( std::move( key ), static_cast<T>( value ) );
      }
    }

    ///@}

    /// \name Functions
    ///@{

    /*!
     * \brief Add (or replace) a unary function.
     * \param name the function name
     * \param f    any callable with signature compatible with `T(T)`
     *             (function pointer, lambda, functor)
     */
    template <typename F>
      requires std::is_invocable_r_v<T, F, T>
    void set_unary_fun( std::string_view name, F && f ) {
      m_unary_fun.insert_or_assign( std::string( name ), unary_function( std::forward<F>( f ) ) );
      drop_user_fun_with_arity( name, 1, 1 );
    }

    /*!
     * \brief Add (or replace) a binary function.
     * \param name the function name
     * \param f    any callable with signature compatible with `T(T,T)`
     */
    template <typename F>
      requires std::is_invocable_r_v<T, F, T, T>
    void set_binary_fun( std::string_view name, F && f ) {
      m_binary_fun.insert_or_assign( std::string( name ), binary_function( std::forward<F>( f ) ) );
      drop_user_fun_with_arity( name, 2, 2 );
    }

    /*!
     * \brief Add (or replace) a function with a variable number of arguments.
     * \param name     the function name
     * \param f        any callable `T(std::span<T const>)`
     * \param min_args minimum number of arguments
     * \param max_args maximum number of arguments (`unlimited` for no limit)
     */
    template <typename F>
      requires std::is_invocable_r_v<T, F, std::span<T const>>
    void set_nary_fun( std::string_view name, F && f, std::size_t min_args = 1, std::size_t max_args = unlimited ) {
      m_nary_fun.insert_or_assign( std::string( name ),
                                   NaryFunction{ min_args, max_args, nary_function( std::forward<F>( f ) ) } );
      drop_user_fun_with_arity( name, min_args, max_args );
    }

    //! `true` if `name` is a unary function.
    [[nodiscard]] bool exist_unary_fun( std::string_view name ) const { return m_unary_fun.contains( name ); }
    //! `true` if `name` is a binary function.
    [[nodiscard]] bool exist_binary_fun( std::string_view name ) const { return m_binary_fun.contains( name ); }
    //! `true` if `name` is a function with a variable number of arguments.
    [[nodiscard]] bool exist_nary_fun( std::string_view name ) const { return m_nary_fun.contains( name ); }
    //! `true` if `name` is a function defined in the input language.
    [[nodiscard]] bool exist_user_fun( std::string_view name ) const { return m_user_fun.contains( name ); }
    //! `true` if `name` is a function of any kind (or the special form `if`).
    [[nodiscard]] bool exist_function( std::string_view name ) const {
      return name == "if" || exist_unary_fun( name ) || exist_binary_fun( name ) ||
             exist_nary_fun( name ) || exist_user_fun( name );
    }
    //! Remove a function defined in the input language.
    bool drop_user_fun( std::string_view name ) {
      auto it = m_user_fun.find( name );
      if ( it == m_user_fun.end() ) return false;
      m_user_fun.erase( it );
      return true;
    }

    //! Read-only access to the unary functions.
    [[nodiscard]] map_fun1 const & unary_functions() const noexcept { return m_unary_fun; }
    //! Read-only access to the binary functions.
    [[nodiscard]] map_fun2 const & binary_functions() const noexcept { return m_binary_fun; }
    //! Read-only access to the functions with a variable number of arguments.
    [[nodiscard]] map_funN const & nary_functions() const noexcept { return m_nary_fun; }
    //! Read-only access to the functions defined in the input language.
    [[nodiscard]] map_user const & user_functions() const noexcept { return m_user_fun; }

    ///@}

    /// \name Output
    ///@{

    /*!
     * \brief Print the functions, constants and variables currently defined.
     */
    void print( std::ostream & s ) const;

    //! Same as `print()`.
    friend std::ostream & operator<<( std::ostream & s, Calculator const & c ) {
      c.print( s );
      return s;
    }

    /*!
     * \brief Write variables and language-defined functions in a format
     *        that `parse_file()` reads back exactly.
     *
     * Constants are not written. Variables whose name is not a plain
     * identifier (e.g. `K-1` from an indexed name) or whose value is not
     * finite are written as comments.
     */
    void save( std::ostream & os ) const;

    //! Same as `save(std::ostream&)` on a file; returns `false` on I/O error.
    bool save( std::filesystem::path const & name ) const {
      std::ofstream os( name );
      if ( !os ) return false;
      save( os );
      return static_cast<bool>( os );
    }

    ///@}

  private:
    // the most recent definition wins: a C++ registration hides a language
    // function of the same name callable with the same number of arguments
    void drop_user_fun_with_arity( std::string_view name, std::size_t lo, std::size_t hi ) {
      auto it = m_user_fun.find( name );
      if ( it != m_user_fun.end() && it->second.params.size() >= lo && it->second.params.size() <= hi ) m_user_fun.erase( it );
    }

    // recursive descent
    T             statement();
    StatementKind classify_statement();
    T             assignment();
    void          definition();
    T             logic_or();
    T             logic_and();
    T             equality();
    T             relation();
    T             sum();
    T             product();
    T             power();
    T             unary();
    T             primary();
    T             if_form();
    T             call_function( std::string const & name, std::size_t name_pos );
    T             call_user( std::string const & name, std::size_t name_pos, UserFunction uf, std::vector<T> const & args );
    std::string   indexed_key( std::string const & name, std::size_t name_pos );

    [[nodiscard]] bool evaluating() const noexcept { return m_skip == 0; }
    [[nodiscard]] static bool truthy( T v ) { return !( v == T( 0 ) ); }
    [[nodiscard]] std::size_t max_args_of( std::string_view name ) const;

    // files
    std::size_t parse_lines( std::istream & in, bool show_err, std::ostream & err_stream,
                             std::string const & source, std::vector<std::filesystem::path> & stack );
    std::size_t process_text( std::string const & text, std::size_t first_line, bool show_err,
                              std::ostream & err_stream, std::string const & source,
                              std::vector<std::filesystem::path> & stack );
    void add_diagnostic( std::string const & source, std::size_t first_line, bool show_err, std::ostream & err_stream );

    // tokenizer
    void next_token();
    [[nodiscard]] char peek( std::size_t offset = 0 ) const noexcept {
      std::size_t const i{ m_pos + offset };
      return i < m_input.size() ? m_input[i] : '\0';
    }
    [[nodiscard]] Cursor save_cursor() const { return { m_pos, m_token_start, m_prev_end, m_token, m_token_string }; }
    void restore_cursor( Cursor c ) {
      m_pos          = c.pos;
      m_token_start  = c.token_start;
      m_prev_end     = c.prev_end;
      m_token        = c.token;
      m_token_string = std::move( c.token_string );
    }

    [[noreturn]] void fail( ErrorCode code ) const { throw Error( code, m_token_string, m_token_start ); }

    void expect( Token tk, ErrorCode code ) {
      if ( m_token != tk ) fail( code );
      next_token();
    }

    // RAII recursion depth counter
    class DepthGuard {
      Calculator & m_c;

    public:
      explicit DepthGuard( Calculator & c ) : m_c( c ) {
        if ( ++m_c.m_depth > max_depth ) {
          --m_c.m_depth;
          m_c.fail( ErrorCode::NestingTooDeep );
        }
      }
      ~DepthGuard() { --m_c.m_depth; }
      DepthGuard( DepthGuard const & )             = delete;
      DepthGuard & operator=( DepthGuard const & ) = delete;
    };

    // RAII skip mode: parse without evaluating (lazy branches)
    class SkipGuard {
      Calculator & m_c;
      bool         m_active;

    public:
      SkipGuard( Calculator & c, bool active ) : m_c( c ), m_active( active ) {
        if ( m_active ) ++m_c.m_skip;
      }
      ~SkipGuard() {
        if ( m_active ) --m_c.m_skip;
      }
      SkipGuard( SkipGuard const & )             = delete;
      SkipGuard & operator=( SkipGuard const & ) = delete;
    };

    // numbers and names
    [[nodiscard]] static std::optional<T> to_number( std::string_view s );
    [[nodiscard]] static std::string index_to_string( T v );
    [[nodiscard]] static std::string format_exact( T v );
    [[nodiscard]] std::optional<std::string> resolve_name( std::string_view name, std::string * bad_index = nullptr ) const;

    // parameter of the innermost language function, if any
    [[nodiscard]] T * local( std::string_view key ) {
      if ( m_frames.empty() ) return nullptr;
      for ( auto & [n, v] : m_frames.back() )
        if ( n == key ) return &v;
      return nullptr;
    }
    // parameter first, then global variable
    [[nodiscard]] T const * lookup( std::string_view key ) const {
      if ( !m_frames.empty() )
        for ( auto const & [n, v] : m_frames.back() )
          if ( n == key ) return &v;
      auto const it{ m_variables.find( std::string( key ) ) };
      return it == m_variables.end() ? nullptr : &it->second;
    }
    [[nodiscard]] static std::size_t index_offset( std::string_view name ) {
      auto const at{ name.find( '@' ) };
      return at == std::string_view::npos ? 0 : at + 1;
    }

    // call a callable reporting exceptions as FunctionError
    template <typename F, typename... Args>
    T invoke_checked( std::string const & name, std::size_t pos, F f, Args const &... args ) {
      try {
        return f( args... );
      } catch ( Error const & e ) {
        // e.g. require() inside the callback: keep the error, report it at the call
        throw Error( e.code(), e.token(), pos, e.detail() );
      } catch ( std::exception const & e ) {
        throw Error( ErrorCode::FunctionError, name, pos, e.what() );
      }
    }
  };

  /*--------------------------------------------------------------------------*/

  template <Number T>
  void
  Calculator<T>::init() {
    m_last_evaluated = T( 0 );

    // same definitions as the historical version
    // set_*_fun also removes a language function with the same name and arity
    set_unary_fun( "abs", []( T x ) -> T { return x > T( 0 ) ? x : T( -x ); } );
    set_unary_fun( "pos", []( T x ) -> T { return x > T( 0 ) ? x : T( 0 ); } );
    set_unary_fun( "neg", []( T x ) -> T { return x > T( 0 ) ? T( 0 ) : x; } );

#define CALC_UNARY( NAME ) \
  set_unary_fun( #NAME, []( T x ) -> T { using std::NAME; return NAME( x ); } )
#define CALC_BINARY( NAME ) \
  set_binary_fun( #NAME, []( T x, T y ) -> T { using std::NAME; return NAME( x, y ); } )

    CALC_UNARY( cos );
    CALC_UNARY( sin );
    CALC_UNARY( tan );
    CALC_UNARY( acos );
    CALC_UNARY( asin );
    CALC_UNARY( atan );
    CALC_UNARY( cosh );
    CALC_UNARY( sinh );
    CALC_UNARY( tanh );
    CALC_UNARY( exp );
    CALC_UNARY( log );
    CALC_UNARY( log10 );
    CALC_UNARY( sqrt );
    CALC_UNARY( ceil );
    CALC_UNARY( floor );
    CALC_BINARY( atan2 );
    CALC_BINARY( pow );

    if constexpr ( std::floating_point<T> ) {
      CALC_UNARY( acosh );
      CALC_UNARY( asinh );
      CALC_UNARY( atanh );
      CALC_UNARY( cbrt );
      CALC_UNARY( exp2 );
      CALC_UNARY( expm1 );
      CALC_UNARY( log1p );
      CALC_UNARY( log2 );
      CALC_UNARY( round );
      CALC_UNARY( trunc );
      CALC_BINARY( hypot );
      CALC_BINARY( fmod );
    }

#undef CALC_UNARY
#undef CALC_BINARY

    set_binary_fun( "max", []( T a, T b ) -> T { return a > b ? a : b; } );
    set_binary_fun( "min", []( T a, T b ) -> T { return a < b ? a : b; } );

    // functions with a variable number of arguments
    set_nary_fun( "max", []( std::span<T const> v ) -> T {
      T r{ v[0] };
      for ( T const & x : v.subspan( 1 ) ) r = x > r ? x : r;
      return r;
    } );
    set_nary_fun( "min", []( std::span<T const> v ) -> T {
      T r{ v[0] };
      for ( T const & x : v.subspan( 1 ) ) r = x < r ? x : r;
      return r;
    } );
    set_nary_fun( "sum", []( std::span<T const> v ) -> T {
      T r{ 0 };
      for ( T const & x : v ) r = r + x;
      return r;
    } );
    set_nary_fun( "mean", []( std::span<T const> v ) -> T {
      T r{ 0 };
      for ( T const & x : v ) r = r + x;
      return r / T( static_cast<double>( v.size() ) );
    } );
    set_nary_fun(
      "clamp",
      []( std::span<T const> v ) -> T {
        if ( v[2] < v[1] ) throw std::domain_error( "upper bound smaller than lower bound" );
        return v[0] < v[1] ? v[1] : ( v[2] < v[0] ? v[2] : v[0] );
      },
      3, 3 );

    // predefined constants, at full precision of T
    if constexpr ( std::floating_point<T> ) {
      set_constant( "pi", std::numbers::pi_v<T> );
      set_constant( "e", std::numbers::e_v<T> );
    } else {
      set_constant( "pi", T( std::numbers::pi ) );
      set_constant( "e", T( std::numbers::e ) );
    }
  }

  /*--------------------------------------------------------------------------*/

  template <Number T>
  std::optional<T>
  Calculator<T>::to_number( std::string_view s ) {
    T value{ 0 };
    // std::from_chars when the standard library provides it for T
    // (locale independent, correctly rounded), otherwise a classic-locale stream.
    if constexpr ( std::floating_point<T> &&
                   requires( char const * p, T & v ) { std::from_chars( p, p, v ); } ) {
      auto const [ptr, ec] = std::from_chars( s.data(), s.data() + s.size(), value );
      if ( ec != std::errc{} || ptr != s.data() + s.size() ) return std::nullopt;
    } else {
      std::istringstream is{ std::string( s ) };
      is.imbue( std::locale::classic() );
      is >> value;
      if ( is.fail() || is.peek() != std::char_traits<char>::eof() ) return std::nullopt;
    }
    return value;
  }

  // Shortest text that reads back to the same value.
  template <Number T>
  std::string
  Calculator<T>::format_exact( T v ) {
    // infinities and NaN have no exact text to look for (inf - inf, NaN - NaN are NaN)
    auto const reads_back = [v]( std::string const & s ) {
      if ( !( ( v - v ) == T( 0 ) ) ) return true;
      auto const r{ to_number( s ) };
      return r.has_value() && *r == v;
    };
    if constexpr ( std::floating_point<T> && requires( char * p, T x ) { std::to_chars( p, p, x ); } ) {
      // some libraries implement to_chars(long double) through double: check
      char buf[128];
      auto const [ptr, ec] = std::to_chars( buf, buf + sizeof( buf ), v );
      if ( ec == std::errc{} ) {
        std::string s( buf, ptr );
        if ( reads_back( s ) ) return s;
      }
    }
    std::streamsize precision{ 6 }; // the stream default
    if constexpr ( std::numeric_limits<T>::is_specialized ) {
      if ( std::numeric_limits<T>::max_digits10 > 0 ) precision = std::numeric_limits<T>::max_digits10;
    }
    std::string s;
    for ( ;; ++precision ) {
      std::ostringstream os;
      os.imbue( std::locale::classic() );
      os.precision( precision );
      os << v;
      s = os.str();
      // more digits than any binary format needs: give up and keep the last text
      if ( reads_back( s ) || precision >= 120 ) break;
    }
    return s;
  }

  // Text used to build the name of an indexed variable `base@index` or `base[index]`.
  // Integral values (up to 2^63) are printed as integers; any other value
  // with the shortest exact representation, so that different values never
  // give the same name.
  template <Number T>
  std::string
  Calculator<T>::index_to_string( T v ) {
    if constexpr ( std::floating_point<T> ) {
      if ( std::isfinite( v ) && v == std::trunc( v ) && std::fabs( v ) < T( 9.2e18 ) )
        return std::to_string( static_cast<long long>( v ) );
    }
    return format_exact( v );
  }

  // `name` -> name used in the variable map.
  // For `base@index` the index is a variable name or a non negative integer literal.
  // Returns nullopt (and the bad index) if the index cannot be resolved.
  template <Number T>
  std::optional<std::string>
  Calculator<T>::resolve_name( std::string_view name, std::string * bad_index ) const {
    auto const at{ name.find( '@' ) };
    if ( at == std::string_view::npos ) return std::string( name );

    std::string_view const base{ name.substr( 0, at ) };
    std::string_view const index{ name.substr( at + 1 ) };

    std::optional<T> value;
    if ( !index.empty() && detail::is_digit( index.front() ) ) {
      bool all_digits{ true };
      for ( char c : index ) all_digits = all_digits && detail::is_digit( c );
      if ( all_digits ) value = to_number( index );
    } else if ( T const * v = lookup( index ) ) {
      value = *v;
    }
    if ( !value ) {
      if ( bad_index != nullptr ) *bad_index = index;
      return std::nullopt;
    }
    std::string res{ base };
    res += index_to_string( *value );
    return res;
  }

  /*--------------------------------------------------------------------------*/

  template <Number T>
  void
  Calculator<T>::set( std::string_view name, T val ) {
    std::string bad;
    auto const key{ resolve_name( name, &bad ) };
    if ( !key ) throw Error( ErrorCode::UnknownVariable, bad, index_offset( name ) );
    if ( m_constants.contains( *key ) ) throw Error( ErrorCode::AssignToConstant, *key, 0 );
    m_variables.insert_or_assign( *key, val );
  }

  template <Number T>
  void
  Calculator<T>::set_constant( std::string_view name, T val ) {
    std::string key( name );
    m_variables.insert_or_assign( key, val );
    m_constants.insert( std::move( key ) );
  }

  template <Number T>
  bool
  Calculator<T>::make_variable( std::string_view name ) {
    auto it = m_constants.find( name );
    if ( it == m_constants.end() ) return false;
    m_constants.erase( it );
    return true;
  }

  template <Number T>
  bool
  Calculator<T>::drop( std::string_view name ) {
    auto const key{ resolve_name( name ) };
    return key && !m_constants.contains( *key ) && m_variables.erase( *key ) > 0;
  }

  template <Number T>
  bool
  Calculator<T>::exist( std::string_view name ) const {
    auto const key{ resolve_name( name ) };
    return key && m_variables.contains( *key );
  }

  template <Number T>
  std::optional<T>
  Calculator<T>::get( std::string_view name ) const {
    auto const key{ resolve_name( name ) };
    if ( !key ) return std::nullopt;
    auto const it{ m_variables.find( *key ) };
    if ( it == m_variables.end() ) return std::nullopt;
    return it->second;
  }

  template <Number T>
  T
  Calculator<T>::get( std::string_view name, bool & ok ) const {
    auto const v{ get( name ) };
    ok = v.has_value();
    return v.value_or( T( 0 ) );
  }

  /*--------------------------------------------------------------------------*/

  template <Number T>
  bool
  Calculator<T>::parse( std::string_view str ) {
    if ( m_busy.value ) throw std::logic_error( "calc::Calculator: parse() called during an evaluation of the same object" );
    struct BusyGuard {
      bool & flag;
      explicit BusyGuard( bool & f ) : flag( f ) { flag = true; }
      ~BusyGuard() { flag = false; }
    } const busy{ m_busy.value };
    m_depth = 0;
    m_skip  = 0;
    m_frames.clear();
    m_input.assign( str );
    m_pos         = 0;
    m_token_start = 0;
    m_prev_end    = 0;
    m_error       = ErrorState{};
    try {
      next_token();
      for ( ;; ) {
        while ( m_token == Token::EndOfExpression ) next_token();
        if ( m_token == Token::EndOfString ) break;
        m_last_evaluated = statement();
        if ( m_token != Token::EndOfExpression && m_token != Token::EndOfString )
          fail( ErrorCode::ExpectedSeparator );
      }
    } catch ( Error const & e ) {
      m_error = { e.code(), e.token(), e.position(), e.detail() };
    } catch ( std::exception const & e ) {
      m_error = { ErrorCode::UnknownError, m_token_string, m_token_start, e.what() };
    } catch ( ... ) {
      m_error = { ErrorCode::UnknownError, m_token_string, m_token_start, {} };
    }
    return m_error.code != ErrorCode::NoError;
  }

  template <Number T>
  T
  Calculator<T>::eval( std::string_view str ) {
    if ( parse( str ) ) throw Error( m_error.code, m_error.token, m_error.position, m_error.detail );
    return m_last_evaluated;
  }

  /*--------------------------------------------------------------------------*\
   |  Files and streams                                                       |
  \*--------------------------------------------------------------------------*/

  template <Number T>
  void
  Calculator<T>::add_diagnostic(
    std::string const & source,
    std::size_t const   first_line,
    bool const          show_err,
    std::ostream &      err_stream
  ) {
    std::size_t const p{ std::min( m_error.position, m_input.size() ) };
    std::size_t       line{ first_line };
    std::size_t       line_start{ 0 };
    for ( std::size_t i{ 0 }; i < p; ++i )
      if ( m_input[i] == '\n' ) {
        ++line;
        line_start = i + 1;
      }
    m_diagnostics.push_back( { source, line, p - line_start + 1, m_error.code, error_message() } );
    if ( show_err ) {
      err_stream << "in file '" << source << "' on line " << line << " found an error\n";
      report_error( err_stream );
    }
  }

  // Ends with a continuation backslash (comments ignored)?
  namespace detail {
    [[nodiscard]] inline bool continues( std::string_view line ) {
      line = line.substr( 0, line.find( '#' ) );
      while ( !line.empty() && is_blank( line.back() ) ) line.remove_suffix( 1 );
      return !line.empty() && line.back() == '\\';
    }

    enum class IncludeKind { None, Ok, Malformed };

    // `include "path"` followed only by blanks or a comment.
    [[nodiscard]] inline IncludeKind parse_include( std::string_view text, std::string & path ) {
      text = trim( text );
      constexpr std::string_view kw{ "include" };
      if ( !text.starts_with( kw ) ) return IncludeKind::None;
      text.remove_prefix( kw.size() );
      if ( !text.empty() && is_ident( text.front() ) ) return IncludeKind::None; // e.g. `includes = 1`
      text = trim( text );
      if ( text.empty() ) return IncludeKind::Malformed;
      if ( text.front() != '"' ) {
        // `include = 3`, `include + 1`, `include(2)` are expressions;
        // `include file.calc` (looks like a path) is a malformed directive
        char const c{ text.front() };
        bool const path_like{ is_alpha( c ) || is_digit( c ) || c == '.' || c == '/' || c == '\\' || c == '~' || c == '\'' };
        return path_like ? IncludeKind::Malformed : IncludeKind::None;
      }
      auto const close{ text.find( '"', 1 ) };
      if ( close == std::string_view::npos || close == 1 ) return IncludeKind::Malformed;
      path = text.substr( 1, close - 1 );
      std::string_view rest{ trim( text.substr( close + 1 ) ) };
      return rest.empty() || rest.front() == '#' ? IncludeKind::Ok : IncludeKind::Malformed;
    }
  } // namespace detail

  template <Number T>
  std::size_t
  Calculator<T>::process_text(
    std::string const &                  text,
    std::size_t const                    first_line,
    bool const                           show_err,
    std::ostream &                       err_stream,
    std::string const &                  source,
    std::vector<std::filesystem::path> & stack
  ) {
    namespace fs = std::filesystem;
    std::string target;
    auto const  kind{ detail::parse_include( text, target ) };
    if ( kind == detail::IncludeKind::None ) {
      if ( !parse( text ) ) return 0;
      add_diagnostic( source, first_line, show_err, err_stream );
      return 1;
    }

    auto include_error = [&]( std::string const & what, std::string const & why ) -> std::size_t {
      m_input = text;
      auto const q{ text.find( '"' ) };
      m_error = { ErrorCode::IncludeError, what, q == std::string::npos ? 0 : q, why };
      add_diagnostic( source, first_line, show_err, err_stream );
      return 1;
    };

    if ( kind == detail::IncludeKind::Malformed ) return include_error( text, "expected: include \"file\"" );

    fs::path p{ target };
    if ( p.is_relative() ) p = fs::path( source ).parent_path() / p;
    std::ifstream   file( p );
    std::error_code dir_ec;
    if ( !file || fs::is_directory( p, dir_ec ) ) return include_error( target, "file not found" );
    std::error_code ec;
    fs::path const  canon{ fs::weakly_canonical( p, ec ) };
    fs::path const  id{ ec ? p : canon };
    if ( std::find( stack.begin(), stack.end(), id ) != stack.end() ) return include_error( target, "recursive include" );
    if ( stack.size() >= max_include_depth ) return include_error( target, "includes nested too deeply" );
    stack.push_back( id );
    std::size_t const nerr{ parse_lines( file, show_err, err_stream, p.string(), stack ) };
    stack.pop_back();
    return nerr;
  }

  template <Number T>
  std::size_t
  Calculator<T>::parse_lines(
    std::istream &                       in,
    bool const                           show_err,
    std::ostream &                       err_stream,
    std::string const &                  source,
    std::vector<std::filesystem::path> & stack
  ) {
    std::string line, text;
    std::size_t nline{ 0 }, first_line{ 0 }, nerr{ 0 };
    while ( std::getline( in, line ) ) {
      ++nline;
      if ( text.empty() ) first_line = nline;
      text += line;
      if ( detail::continues( line ) ) {
        text += '\n';
        continue;
      }
      nerr += process_text( text, first_line, show_err, err_stream, source, stack );
      text.clear();
    }
    if ( !text.empty() ) nerr += process_text( text, first_line, show_err, err_stream, source, stack );
    return nerr;
  }

  template <Number T>
  std::size_t
  Calculator<T>::parse_stream(
    std::istream &   in,
    bool const       show_err,
    std::ostream &   err_stream,
    std::string_view source_name
  ) {
    if ( m_busy.value ) throw std::logic_error( "calc::Calculator: parse_stream() called during an evaluation of the same object" );
    m_diagnostics.clear();
    std::vector<std::filesystem::path> stack;
    return parse_lines( in, show_err, err_stream, std::string( source_name ), stack );
  }

  template <Number T>
  bool
  Calculator<T>::parse_file(
    std::filesystem::path const & name,
    bool const                    show_err,
    std::ostream &                err_stream
  ) {
    if ( m_busy.value ) throw std::logic_error( "calc::Calculator: parse_file() called during an evaluation of the same object" );
    m_diagnostics.clear();
    std::ifstream   stream( name );
    std::error_code dir_ec;
    if ( !stream || std::filesystem::is_directory( name, dir_ec ) ) {
      m_diagnostics.push_back( { name.string(), 0, 0, ErrorCode::IncludeError,
                                 detail::make_message( ErrorCode::IncludeError, name.string(), "cannot open file" ) } );
      if ( show_err ) err_stream << "ERROR in opening file '" << name.string() << "'\n";
      return true;
    }
    std::error_code                    ec;
    auto const                         canon{ std::filesystem::weakly_canonical( name, ec ) };
    std::vector<std::filesystem::path> stack{ ec ? name : canon };
    return parse_lines( stream, show_err, err_stream, name.string(), stack ) > 0;
  }

  /*--------------------------------------------------------------------------*\
   |  Output                                                                  |
  \*--------------------------------------------------------------------------*/

  template <Number T>
  void
  Calculator<T>::report_error( std::ostream & s ) const {
    if ( m_error.code == ErrorCode::NoError ) {
      s << "No error found\n";
      return;
    }
    s << error_message() << '\n';
    // show only the line containing the error
    std::size_t const p{ std::min( m_error.position, m_input.size() ) };
    std::size_t const nl{ p == 0 ? std::string::npos : m_input.rfind( '\n', p - 1 ) };
    std::size_t const begin{ nl == std::string::npos ? 0 : nl + 1 };
    std::size_t const end{ std::min( m_input.find( '\n', p ), m_input.size() ) };
    s << "\t: " << std::string_view( m_input ).substr( begin, end - begin ) << '\n'
      << "\t: " << std::string( p - begin, '-' ) << "^\n";
  }

  template <Number T>
  void
  Calculator<T>::print( std::ostream & s ) const {
    s << "\nUNARY FUNCTIONS\n";
    for ( auto const & [name, f] : m_unary_fun ) s << name << ", ";
    s << "\n\nBINARY FUNCTIONS\n";
    for ( auto const & [name, f] : m_binary_fun ) s << name << ", ";
    s << "\n\nN-ARY FUNCTIONS\n";
    for ( auto const & [name, f] : m_nary_fun ) s << name << ", ";
    if ( !m_user_fun.empty() ) {
      s << "\n\nUSER FUNCTIONS\n";
      for ( auto const & [name, f] : m_user_fun ) {
        s << name << '(';
        for ( std::size_t i{ 0 }; i < f.params.size(); ++i ) s << ( i > 0 ? ", " : "" ) << f.params[i];
        s << ") = " << f.body << '\n';
      }
    }
    s << "\n\nVARIABLES\n";
    for ( auto const & [name, v] : m_variables )
      s << name << " = " << v << ( m_constants.contains( name ) ? "  (constant)" : "" ) << '\n';
    s << "END LIST\n";
  }

  template <Number T>
  void
  Calculator<T>::save( std::ostream & os ) const {
    os << "# variables and functions saved by calc " << version << '\n';
    for ( auto const & [name, v] : m_variables ) {
      if ( m_constants.contains( name ) ) continue;
      bool finite;
      if constexpr ( std::floating_point<T> ) finite = std::isfinite( v );
      else finite = ( v - v ) == T( 0 );
      // `pi` and `e` are constants in a new calculator: assigning them would fail
      bool const predefined{ name == "pi" || name == "e" };
      bool const ok{ finite && detail::is_plain_identifier( name ) && !predefined };
      os << ( ok ? "" : "# not readable: " ) << name << " = " << format_exact( v ) << '\n';
    }
    for ( auto const & [name, f] : m_user_fun ) {
      os << name << '(';
      for ( std::size_t i{ 0 }; i < f.params.size(); ++i ) os << ( i > 0 ? ", " : "" ) << f.params[i];
      os << ") = " << f.body << '\n';
    }
  }

  /*--------------------------------------------------------------------------*\
   |  Recursive descent parser                                                |
  \*--------------------------------------------------------------------------*/

  // Look ahead (without evaluating) to decide what the statement is.
  template <Number T>
  typename Calculator<T>::StatementKind
  Calculator<T>::classify_statement() {
    if ( m_token != Token::Variable ) return StatementKind::Expression;
    Cursor        saved{ save_cursor() };
    StatementKind kind{ StatementKind::Expression };
    try {
      next_token();
      if ( m_token == Token::OpenPar ) {
        // name '(' [ id { ',' id } ] ')' '='
        next_token();
        bool ok{ true };
        if ( m_token == Token::Variable ) {
          for ( ;; ) {
            next_token();
            if ( m_token != Token::Comma ) break;
            next_token();
            if ( m_token != Token::Variable ) {
              ok = false;
              break;
            }
          }
        }
        if ( ok && m_token == Token::ClosePar ) {
          next_token();
          if ( m_token == Token::Assign ) kind = StatementKind::Definition;
        }
      } else {
        // name { '[' ... ']' } '='
        bool balanced{ true };
        while ( balanced && m_token == Token::OpenBracket ) {
          int depth{ 0 };
          do {
            if ( m_token == Token::OpenBracket ) ++depth;
            else if ( m_token == Token::CloseBracket ) --depth;
            else if ( m_token == Token::EndOfExpression || m_token == Token::EndOfString ) {
              balanced = false;
              break;
            }
            next_token();
          } while ( depth > 0 );
        }
        if ( balanced && m_token == Token::Assign ) kind = StatementKind::Assignment;
      }
    } catch ( Error const & ) {
      // e.g. an invalid number after the first syntax error: the parser reports
      // the error it meets first
      kind = StatementKind::Expression;
    }
    restore_cursor( std::move( saved ) );
    return kind;
  }

  template <Number T>
  T
  Calculator<T>::statement() {
    DepthGuard const guard{ *this };
    switch ( classify_statement() ) {
      case StatementKind::Assignment: return assignment();
      case StatementKind::Definition:
        if ( m_depth > 1 || !m_frames.empty() )
          throw Error( ErrorCode::BadPosition, m_token_string, m_token_start,
                       "a function can be defined only by a whole statement" );
        definition();
        return m_last_evaluated;
      case StatementKind::Expression: break;
    }
    return logic_or();
  }

  // Name of a variable with its `[index]` suffixes; consumes the brackets.
  template <Number T>
  std::string
  Calculator<T>::indexed_key( std::string const & name, std::size_t const name_pos ) {
    std::string                bad;
    std::optional<std::string> key{ resolve_name( name, &bad ) };
    if ( !key ) {
      if ( evaluating() ) throw Error( ErrorCode::UnknownVariable, bad, name_pos + index_offset( name ) );
      key = name;
    }
    bool first{ index_offset( name ) == 0 }; // `A@i[j]` is `A<i>_<j>`
    while ( m_token == Token::OpenBracket ) {
      next_token();
      T const idx{ statement() };
      expect( Token::CloseBracket, ErrorCode::ExpectedCloseBracket );
      if ( !first ) *key += '_';
      *key += index_to_string( idx );
      first = false;
    }
    return *key;
  }

  // name { '[' statement ']' } '=' statement
  template <Number T>
  T
  Calculator<T>::assignment() {
    std::string const name{ m_token_string };
    std::size_t const name_pos{ m_token_start };
    next_token();
    std::string const key{ indexed_key( name, name_pos ) };
    expect( Token::Assign, ErrorCode::BadPosition );
    T const res{ statement() };
    if ( evaluating() ) {
      if ( T * p = local( key ) ) {
        *p = res; // parameter of the current language function
      } else {
        if ( m_constants.contains( key ) ) throw Error( ErrorCode::AssignToConstant, key, name_pos );
        m_variables.insert_or_assign( key, res );
      }
    }
    return res;
  }

  // name '(' [ id { ',' id } ] ')' '=' statement
  template <Number T>
  void
  Calculator<T>::definition() {
    std::string const name{ m_token_string };
    std::size_t const name_pos{ m_token_start };
    if ( name.find( '@' ) != std::string::npos ) fail( ErrorCode::BadPosition );
    UserFunction uf;
    next_token(); // name
    next_token(); // '('
    while ( m_token == Token::Variable ) {
      if ( m_token_string.find( '@' ) != std::string::npos ||
           std::find( uf.params.begin(), uf.params.end(), m_token_string ) != uf.params.end() )
        fail( ErrorCode::BadPosition );
      uf.params.push_back( m_token_string );
      next_token();
      if ( m_token == Token::Comma ) next_token();
    }
    next_token(); // ')'
    next_token(); // '='
    std::size_t const body_start{ m_token_start };
    {
      SkipGuard const skip{ *this, true }; // check the syntax of the body
      (void) statement();
    }
    if ( m_token != Token::EndOfExpression && m_token != Token::EndOfString ) fail( ErrorCode::ExpectedSeparator );
    uf.body = detail::join_continued( detail::trim( std::string_view( m_input ).substr( body_start, m_prev_end - body_start ) ) );
    if ( evaluating() ) {
      (void) name_pos;
      m_user_fun.insert_or_assign( name, std::move( uf ) );
    }
  }

  // or := and { '||' and }      (short circuit)
  template <Number T>
  T
  Calculator<T>::logic_or() {
    T lval{ logic_and() };
    while ( m_token == Token::Or ) {
      next_token();
      bool const l{ truthy( lval ) };
      T          rval{ 0 };
      {
        SkipGuard const skip{ *this, l };
        rval = logic_and();
      }
      lval = ( l || truthy( rval ) ) ? T( 1 ) : T( 0 );
    }
    return lval;
  }

  // and := equality { '&&' equality }      (short circuit)
  template <Number T>
  T
  Calculator<T>::logic_and() {
    T lval{ equality() };
    while ( m_token == Token::And ) {
      next_token();
      bool const l{ truthy( lval ) };
      T          rval{ 0 };
      {
        SkipGuard const skip{ *this, !l };
        rval = equality();
      }
      lval = ( l && truthy( rval ) ) ? T( 1 ) : T( 0 );
    }
    return lval;
  }

  // equality := relation { ('==' | '!=') relation }
  template <Number T>
  T
  Calculator<T>::equality() {
    T lval{ relation() };
    while ( m_token == Token::Equal || m_token == Token::NotEqual ) {
      bool const eq{ m_token == Token::Equal };
      next_token();
      T const rval{ relation() };
      lval = ( ( lval == rval ) == eq ) ? T( 1 ) : T( 0 );
    }
    return lval;
  }

  // relation := sum { ('<' | '<=' | '>' | '>=') sum }
  template <Number T>
  T
  Calculator<T>::relation() {
    T lval{ sum() };
    for ( ;; ) {
      Token const op{ m_token };
      if ( op != Token::Less && op != Token::LessEq && op != Token::Greater && op != Token::GreaterEq ) break;
      next_token();
      T const rval{ sum() };
      bool    r{ false };
      switch ( op ) {
        case Token::Less:      r = lval < rval; break;
        case Token::LessEq:    r = lval <= rval; break;
        case Token::Greater:   r = lval > rval; break;
        case Token::GreaterEq: r = lval >= rval; break;
        default:               break;
      }
      lval = r ? T( 1 ) : T( 0 );
    }
    return lval;
  }

  // sum := product { ('+'|'-') product }
  template <Number T>
  T
  Calculator<T>::sum() {
    T lval{ product() };
    while ( m_token == Token::Plus || m_token == Token::Minus ) {
      bool const do_plus{ m_token == Token::Plus };
      next_token();
      T const rval{ product() };
      if ( evaluating() ) lval = do_plus ? T( lval + rval ) : T( lval - rval );
    }
    return lval;
  }

  // product := power { ('*'|'/'|'%') power }
  template <Number T>
  T
  Calculator<T>::product() {
    T lval{ power() };
    while ( m_token == Token::Times || m_token == Token::Divide || m_token == Token::Modulo ) {
      Token const       op{ m_token };
      std::string const op_text{ m_token_string };
      std::size_t const op_pos{ m_token_start };
      next_token();
      T const rval{ power() };
      if ( !evaluating() ) continue;
      if ( op == Token::Times ) {
        lval = lval * rval;
      } else {
        if ( rval == T( 0 ) ) throw Error( ErrorCode::DivideByZero, op_text, op_pos );
        if ( op == Token::Divide ) {
          lval = lval / rval;
        } else if constexpr ( detail::has_fmod<T> ) {
          lval = detail::call_fmod( lval, rval );
        } else {
          throw Error( ErrorCode::BadPosition, op_text, op_pos, "'%' needs fmod for this number type" );
        }
      }
    }
    return lval;
  }

  // power := unary [ ('^'|'**') power ]   (right associative)
  template <Number T>
  T
  Calculator<T>::power() {
    DepthGuard const guard{ *this };
    T const          base{ unary() };
    if ( m_token != Token::Power ) return base;
    next_token();
    T const expo{ power() };
    if ( !evaluating() ) return base;
    using std::pow;
    return pow( base, expo );
  }

  // unary := ('+'|'-'|'!') unary | primary
  template <Number T>
  T
  Calculator<T>::unary() {
    DepthGuard const guard{ *this };
    switch ( m_token ) {
      case Token::Minus: next_token(); return -unary();
      case Token::Plus:  next_token(); return unary();
      case Token::Not:   next_token(); return truthy( unary() ) ? T( 0 ) : T( 1 );
      default:           return primary();
    }
  }

  // 'if' '(' cond ',' a ',' b ')' — only the selected branch is evaluated
  template <Number T>
  T
  Calculator<T>::if_form() {
    next_token(); // eat '('
    T const cond{ statement() };
    expect( Token::Comma, ErrorCode::ExpectedComma );
    bool const first{ truthy( cond ) };
    T          a{ 0 }, b{ 0 };
    {
      SkipGuard const skip{ *this, !first };
      a = statement();
    }
    expect( Token::Comma, ErrorCode::ExpectedComma );
    {
      SkipGuard const skip{ *this, first };
      b = statement();
    }
    expect( Token::ClosePar, ErrorCode::ExpectedClosePar );
    return first ? a : b;
  }

  template <Number T>
  std::size_t
  Calculator<T>::max_args_of( std::string_view name ) const {
    std::size_t m{ 0 };
    if ( auto u = m_user_fun.find( name ); u != m_user_fun.end() ) m = std::max( m, u->second.params.size() );
    if ( m_unary_fun.contains( name ) ) m = std::max<std::size_t>( m, 1 );
    if ( m_binary_fun.contains( name ) ) m = std::max<std::size_t>( m, 2 );
    if ( auto n = m_nary_fun.find( name ); n != m_nary_fun.end() ) m = std::max( m, n->second.max_args );
    return m;
  }

  // name '(' [ statement { ',' statement } ] ')'   (current token is '(')
  template <Number T>
  T
  Calculator<T>::call_function( std::string const & name, std::size_t const name_pos ) {
    next_token(); // eat '('
    std::vector<T>    args;
    std::size_t const max_args{ max_args_of( name ) };
    if ( m_token != Token::ClosePar ) {
      for ( ;; ) {
        args.push_back( statement() );
        if ( m_token == Token::Comma ) {
          next_token();
          continue;
        }
        if ( m_token == Token::ClosePar ) break;
        fail( args.size() < max_args ? ErrorCode::ExpectedComma : ErrorCode::ExpectedClosePar );
      }
    }
    next_token(); // eat ')'
    if ( !evaluating() ) return T( 0 );

    std::size_t const n{ args.size() };
    if ( auto u = m_user_fun.find( name ); u != m_user_fun.end() && u->second.params.size() == n )
      return call_user( name, name_pos, u->second, args );
    if ( n == 1 )
      if ( auto f = m_unary_fun.find( name ); f != m_unary_fun.end() )
        return invoke_checked( name, name_pos, f->second, args[0] );
    if ( n == 2 )
      if ( auto f = m_binary_fun.find( name ); f != m_binary_fun.end() )
        return invoke_checked( name, name_pos, f->second, args[0], args[1] );
    if ( auto f = m_nary_fun.find( name ); f != m_nary_fun.end() && n >= f->second.min_args && n <= f->second.max_args )
      return invoke_checked( name, name_pos, f->second.function, std::span<T const>( args ) );

    throw Error( ErrorCode::WrongArgumentCount, name, name_pos, "got " + std::to_string( n ) + " argument(s)" );
  }

  // Evaluate the body of a language-defined function with its parameters bound.
  template <Number T>
  T
  Calculator<T>::call_user(
    std::string const &    name,
    std::size_t const      name_pos,
    UserFunction           uf, // copy: the function may be redefined while running
    std::vector<T> const & args
  ) {
    // restores input, cursor and the parameter frame on every exit path
    struct Restore {
      Calculator & c;
      std::string  input;
      Cursor       cursor;
      bool         pushed{ false };
      ~Restore() {
        if ( pushed ) c.m_frames.pop_back();
        c.m_input = std::move( input );
        c.restore_cursor( std::move( cursor ) );
      }
    };
    try {
      DepthGuard const guard{ *this };
      Frame            frame;
      for ( std::size_t i{ 0 }; i < uf.params.size(); ++i ) frame.emplace_back( uf.params[i], args[i] );
      Restore restore{ *this, m_input, save_cursor() };
      m_frames.push_back( std::move( frame ) );
      restore.pushed = true;
      m_input = uf.body;
      m_pos = m_token_start = m_prev_end = 0;
      next_token();
      T const res{ statement() };
      if ( m_token != Token::EndOfExpression && m_token != Token::EndOfString ) fail( ErrorCode::ExpectedSeparator );
      return res;
    } catch ( Error const & e ) {
      // report at the call site; keep the innermost message only once
      if ( e.code() == ErrorCode::NestingTooDeep ) throw Error( e.code(), name, name_pos );
      throw Error( ErrorCode::FunctionError, name, name_pos,
                   e.code() == ErrorCode::FunctionError ? e.detail() : std::string( e.what() ) );
    }
  }

  // primary := number | '(' statement ')' | variable | call | if
  template <Number T>
  T
  Calculator<T>::primary() {
    switch ( m_token ) {
      case Token::OpenPar: {
        next_token(); // eat '('
        T const val{ statement() };
        expect( Token::ClosePar, ErrorCode::ExpectedClosePar );
        return val;
      }

      case Token::Number: {
        auto const val{ to_number( m_token_string ) };
        if ( !val ) fail( ErrorCode::InvalidNumber );
        next_token();
        return *val;
      }

      case Token::Variable: {
        std::string const name{ m_token_string };
        std::size_t const name_pos{ m_token_start };
        next_token();

        if ( m_token == Token::OpenPar ) {
          bool const is_fun{ m_user_fun.contains( name ) || m_unary_fun.contains( name ) ||
                             m_binary_fun.contains( name ) || m_nary_fun.contains( name ) };
          if ( name == "if" && !is_fun ) return if_form();
          // when not evaluating (e.g. the body of a definition) any name
          // followed by '(' is a call: the function may be defined later
          if ( is_fun || !evaluating() ) return call_function( name, name_pos );
        }

        std::string const key{ indexed_key( name, name_pos ) };
        if ( !evaluating() ) return T( 0 );
        if ( T const * v = lookup( key ) ) return *v;
        if ( exist_function( name ) ) fail( ErrorCode::ExpectedOpenPar );
        throw Error( ErrorCode::UnknownVariable, key == name ? name : key, name_pos );
      }

      case Token::EndOfExpression:
      case Token::EndOfString:
        fail( ErrorCode::UnexpectedEnd );

      default:
        fail( ErrorCode::BadPosition );
    }
  }

  /*--------------------------------------------------------------------------*\
   |  Tokenizer                                                               |
  \*--------------------------------------------------------------------------*/

  template <Number T>
  void
  Calculator<T>::next_token() {
    m_token_string.clear();
    m_prev_end = m_pos;

    // blanks, comments and line continuations ('\' before the newline)
    for ( ;; ) {
      while ( detail::is_blank( peek() ) ) ++m_pos;
      if ( peek() == '#' )
        while ( m_pos < m_input.size() && m_input[m_pos] != '\n' ) ++m_pos;
      if ( peek() == '\\' ) {
        std::size_t q{ m_pos + 1 };
        while ( q < m_input.size() && detail::is_blank( m_input[q] ) ) ++q;
        if ( q < m_input.size() && m_input[q] == '#' )
          while ( q < m_input.size() && m_input[q] != '\n' ) ++q;
        if ( q >= m_input.size() ) {
          m_pos = q;
          continue;
        }
        if ( m_input[q] == '\n' ) {
          m_pos = q + 1;
          continue;
        }
      }
      break;
    }

    m_token_start = m_pos;

    if ( m_pos >= m_input.size() ) {
      m_token        = Token::EndOfString;
      m_token_string = "end of input";
      return;
    }

    char const c{ m_input[m_pos] };

    if ( detail::is_alpha( c ) ) {
      m_token = Token::Variable;
      while ( detail::is_ident( peek() ) ) m_token_string += m_input[m_pos++];
      return;
    }

    // number: digits [ '.' digits ] [ ('e'|'E') ['+'|'-'] digits ]   or   '.' digits ...
    if ( detail::is_digit( c ) || ( c == '.' && detail::is_digit( peek( 1 ) ) ) ) {
      m_token = Token::Number;
      while ( detail::is_digit( peek() ) ) m_token_string += m_input[m_pos++];
      if ( peek() == '.' ) {
        m_token_string += m_input[m_pos++];
        while ( detail::is_digit( peek() ) ) m_token_string += m_input[m_pos++];
      }
      if ( peek() == 'e' || peek() == 'E' ) {
        m_token_string += m_input[m_pos++];
        if ( peek() == '+' || peek() == '-' ) m_token_string += m_input[m_pos++];
        if ( !detail::is_digit( peek() ) ) fail( ErrorCode::InvalidNumber );
        while ( detail::is_digit( peek() ) ) m_token_string += m_input[m_pos++];
      }
      return;
    }

    // two-character operators
    char const c2{ peek( 1 ) };
    auto two = [&]( Token tk ) {
      m_token        = tk;
      m_token_string = std::string{ c, c2 };
      m_pos += 2;
    };
    if ( c == '*' && c2 == '*' ) return two( Token::Power );
    if ( c == '<' && c2 == '=' ) return two( Token::LessEq );
    if ( c == '>' && c2 == '=' ) return two( Token::GreaterEq );
    if ( c == '=' && c2 == '=' ) return two( Token::Equal );
    if ( c == '!' && c2 == '=' ) return two( Token::NotEqual );
    if ( c == '&' && c2 == '&' ) return two( Token::And );
    if ( c == '|' && c2 == '|' ) return two( Token::Or );

    ++m_pos;
    m_token_string = c;
    switch ( c ) {
      case '+':  m_token = Token::Plus;         break;
      case '-':  m_token = Token::Minus;        break;
      case '*':  m_token = Token::Times;        break;
      case '/':  m_token = Token::Divide;       break;
      case '%':  m_token = Token::Modulo;       break;
      case '^':  m_token = Token::Power;        break;
      case '<':  m_token = Token::Less;         break;
      case '>':  m_token = Token::Greater;      break;
      case '!':  m_token = Token::Not;          break;
      case '(':  m_token = Token::OpenPar;      break;
      case ')':  m_token = Token::ClosePar;     break;
      case '[':  m_token = Token::OpenBracket;  break;
      case ']':  m_token = Token::CloseBracket; break;
      case '=':  m_token = Token::Assign;       break;
      case ',':  m_token = Token::Comma;        break;
      case ';':  m_token = Token::EndOfExpression; break;
      case '\n':
        m_token        = Token::EndOfExpression;
        m_token_string = "newline";
        break;
      default:   m_token = Token::Unrecognized; break;
    }
  }

} // namespace calc

/*!
 * \brief Legacy namespace (versions <= 5): use `calc` instead.
 */
namespace calc_defs {
  //! \cond LEGACY
  using ::calc::Calculator;
  //! \endcond
}

/*!
 * \brief Legacy namespace (versions <= 5): use `calc` instead.
 */
namespace calc_load {
  //! \cond LEGACY
  using ::calc::Calculator;
  //! \endcond
}

#endif // CALC_HH
