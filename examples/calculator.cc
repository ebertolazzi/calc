// Interactive calculator built on calc::Calculator.
//
//   > a = 2
//   2
//   > a*pi
//   6.28319
//   > list        (print functions and variables)
//   > quit        (or exit, bye, end, Ctrl-D)

#include "calc.hh"

#include <iostream>
#include <string>

int
main() {
  calc::Calculator<double> ee;
  std::string              line;

  for ( ;; ) {
    std::cout << "> " << std::flush;
    if ( !std::getline( std::cin, line ) ) break;
    if ( line == "end" || line == "bye" || line == "quit" || line == "exit" ) break;
    if ( line == "list" ) {
      std::cout << ee;
    } else if ( ee.parse( line ) ) {
      ee.report_error( std::cout );
    } else {
      std::cout << ee.get_value() << '\n';
    }
  }
  std::cout << "\nbye\n";
}
