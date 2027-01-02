#include "larpsouls/knockback.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace larpsouls::combat::knockback;
int main(){
    const auto left=melee({1,0},{0,-1}),right=melee({1,0},{0,1});
    assert(left.y<-.7&&right.y>.7&&left.x>0&&right.x>0);
    assert(melee({1,0},{-1,0}).x==1.);
    assert(melee({1,0},{0,0}).x==1.);
    for(int a=0;a<360;++a)for(int b=0;b<360;++b){
        const double x=a*3.141592653589793/180.,y=b*3.141592653589793/180.;
        const XY out{std::cos(x),std::sin(x)},t{std::cos(y),std::sin(y)};
        const auto d=melee(out,t);
        assert(std::abs(std::hypot(d.x,d.y)-1.)<1e-12);
        assert(d.x*out.x+d.y*out.y>0.);
    }
    assert(distance(0)==0&&distance(65)==65&&distance(200)==200&&distance(300)==200);
    assert(distance(-5)==0&&distance(std::numeric_limits<double>::quiet_NaN())==0);
    std::puts("KNOCKBACK_TEST_PASS 129600 direction pairs");
}
