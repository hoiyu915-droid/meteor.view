#include "../Geometry.hpp"
#include <cassert>
using namespace Meteor;
int main(){
  std::vector<float> store; Path p(store);
  assert(p.parse("M 2 -1 l+3.5.5 2.5,-.5 H10V20 h-6 v3 z m4 4"));
  assert(p.x==6&&p.y==3);
  assert(p.parse("M10 10 A 10 20 0 0 1 30 10 a10 20 0 01-20 0Z"));
  assert(p.bounds.t<=-9.99&&p.bounds.b>=29.99);
  assert(p.parse("m1 0c4 5 6 7 8 9s-1 -2 -3 -4q1 5 9 -2t35 6"));
  assert(!p.parse("M4,2c2 3 4 4"));
  assert(!p.parse("11,2Q3,4 8,3"));
  assert(!p.parse("M. 3"));
  assert(!p.parse("M 2 3 A1 2 0 2 0 10 10"));
  assert(!p.parse("M1,1zzz 2"));
  auto t=CGAffineTransformIdentity;
  assert(transform("translate(10,20) scale(2) rotate(90)",t));
  auto point=CGPointApplyAffineTransform({3,4},t);
  assert(std::abs(point.x-2)<1e-8&&std::abs(point.y-26)<1e-8);
  assert(std::abs(length("25.4mm",0)-96)<1e-8);
  assert(number("5.3e-1")>0.52999);
  puts("PASS compact geometry, relative path, arcs, transforms, malformed paths");
}
