#include "larpsouls/charged_slash.hpp"
#include <cassert>
#include <limits>
using namespace larpsouls::charged_slash;
int main(){
  auto a=basis({0,0,0},{0,1,0},{1,0,0},{1,1,0});
  assert(a.valid&&std::abs(a.direction.x-1.)<1e-9&&std::abs(a.direction.y)<1e-9&&a.span.y>0&&std::abs(a.span.dot(a.direction))<1e-6);
  auto b=basis({0,1,0},{0,0,0},{1,0,0},{1,1,0});
  assert(b.valid&&std::abs(b.direction.y)<1e-9&&b.span.y<0);
  assert(!basis({0,0,0},{0,0,0},{1,0,0},{1,0,0}).valid);
  assert(!basis({0,0,0},{1,0,0},{0,0,0},{1,0,0}).valid);
  assert(!basis({0,0,0},{1,0,0},{1,0,0},{1,0,0}).valid);
  const Vec aimed=Vec{1,.2,-.3}.unit();
  const auto pitched=basis({0,0,0},{0,1,1},aimed,{0,0,1});
  assert(pitched.valid&&(pitched.direction-aimed).len()<1e-9);
  for(const Vec eye:{Vec{0,0,64},Vec{-320,60,90},Vec{-200,-65,130}}){
    const Vec body{0,0,0},mid{60,-30,20};
    const Vec start=spawn_center(eye,aimed,body,mid);
    for(double d:{0.,80.,400.,884.}){
      const Vec q=start+aimed*d-eye;
      assert((q-aimed*q.dot(aimed)).len()<1e-8);
    }
    assert((start-body).dot(aimed)>=25.-1e-8&&(start-body).dot(aimed)<=110.+1e-8);
  }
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
