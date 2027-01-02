#include "larpsouls/charged_slash.hpp"
#include <cassert>
#include <limits>
using namespace larpsouls::charged_slash;
int main(){
  auto a=basis({0,0,0},{0,1,0},{1,0,0},{1,1,0});
  assert(a.valid&&a.direction.x>.8&&a.direction.y>0&&std::abs(a.span.dot(a.direction))<1e-6);
  auto b=basis({0,1,0},{0,0,0},{1,0,0},{1,1,0});
  assert(b.valid&&b.direction.y<0);
  assert(!basis({0,0,0},{0,0,0},{1,0,0},{1,0,0}).valid);
  assert(!basis({0,0,0},{1,0,0},{0,0,0},{1,0,0}).valid);
  assert(!basis({0,0,0},{1,0,0},{1,0,0},{1,0,0}).valid);
  assert(station(0)==-1&&station(spans)==1&&bulge(0)==bow&&bulge(-1)==0);
  assert(2*half_width/spans<2*radius);
  assert(before_wall(.2,.4)&&!before_wall(.4,.4)&&!before_wall(.6,.4));
  assert(before_wall(1.,2.));
  assert(travel(.2,0.)==max_step*speed);
  assert(travel(.1,lifetime)==0);
  for(int Hz:{15,30,60,120,240}){
    double age=0,distance=0;
    while(age<lifetime-1e-9){
      double remaining=1./Hz;
      while(remaining>1e-6&&age<lifetime-1e-9){
        double dt=std::min(remaining,max_step),d=travel(dt,age);
        distance+=d;age+=d/speed;remaining-=dt;
      }
    }
    assert(std::abs(distance-speed*lifetime)<1e-5);
  }
  assert(travel(std::numeric_limits<double>::quiet_NaN(),0)==0);
}
