#include "../firmware/core/engine.h"
#include <initializer_list>
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
 HqEngine tank{};hq::Fish fish{};fish.x=160;fish.y=120;
 unsigned samples=0;double error=0;
 for(int speed: {0,24,87})for(int facing: {-1,1})for(int n=0;n<120;n++){
    fish.facingRight=facing>0;fish.vx=speed*facing;fish.vy=0;fish.tailPhase=n*6.2831853f/120;
    auto pose=hq::swimPose(tank,fish);float effort=std::fmin(1.f,std::fabs(fish.vx)/52.f);
    double bob=std::sin(fish.tailPhase-.9f)*(1.4+1.4*effort);
    double tail=std::sin(fish.tailPhase)*(3.5+3.5*effort);
    auto head=pose.point(18,0),rear=pose.point(-12,0,.38f),tip=pose.point(-18,0,1);
    error=std::fmax(error,std::fabs(head.y-(fish.y+bob)));
    error=std::fmax(error,std::fabs(rear.y-(fish.y+bob+tail*.38)));
    error=std::fmax(error,std::fabs(tip.y-(fish.y+bob+tail)));
    ++samples;
 }
 assert(error<.03);std::printf("%u poses, max deviation %.4f pixels from the reference sine equations\n",samples,error);
}

