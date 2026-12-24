#include "calc.hh" // must be first: checks the header is self-contained

double other_tu();

int
main() {
  calc::Calculator<double> c;
  return ( c.eval( "1+1" ) == 2 && other_tu() == 3 ) ? 0 : 1;
}
