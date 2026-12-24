#include "calc.hh" // second translation unit: no ODR / multiple definition errors

double
other_tu() {
  calc::Calculator<double> c;
  return c.eval( "1+2" );
}
