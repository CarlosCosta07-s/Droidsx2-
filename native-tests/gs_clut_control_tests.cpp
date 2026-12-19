#include "droidsx2/core/ps2/gs_clut_control.hpp"
#include <cstdlib>
#include <iostream>
namespace {
int failures=0;
void check(bool ok,const char* msg){if(!ok){++failures;std::cerr<<"FAIL: "<<msg<<'\n';}}
std::uint64_t makeTex0(std::uint8_t psm,std::uint16_t cbp,std::uint8_t cld){
 return (static_cast<std::uint64_t>(psm)<<20U)|(static_cast<std::uint64_t>(cbp&0x3FFFU)<<37U)|(static_cast<std::uint64_t>(cld&7U)<<61U);
}
void indexed(){
 using namespace droidsx2::core::ps2; GsClutControl c;
 for(const std::uint8_t psm:{0x13U,0x14U,0x1BU,0x24U,0x2CU}){
  const auto d=c.evaluate(makeTex0(psm,0x123U,1U));
  check(d.action==GsClutLoadAction::Load&&d.basePointer==0x123U,"CLD1 loads indexed PSM");
 }
}
void caches(){
 using namespace droidsx2::core::ps2; GsClutControl c;
 auto d=c.evaluate(makeTex0(0x13U,0x111U,2U));
 check(d.action==GsClutLoadAction::LoadAndUpdateCbp0&&c.cachedCbp0()==0x111U,"CLD2 updates CBP0");
 d=c.evaluate(makeTex0(0x14U,0x222U,3U));
 check(d.action==GsClutLoadAction::LoadAndUpdateCbp1&&c.cachedCbp1()==0x222U,"CLD3 updates CBP1");
 check(!c.evaluate(makeTex0(0x13U,0x111U,4U)).loads(),"CLD4 skips CBP0 hit");
 check(c.evaluate(makeTex0(0x13U,0x112U,4U)).loads(),"CLD4 loads CBP0 miss");
 check(!c.evaluate(makeTex0(0x13U,0x222U,5U)).loads(),"CLD5 skips CBP1 hit");
 check(c.evaluate(makeTex0(0x13U,0x223U,5U)).loads(),"CLD5 loads CBP1 miss");
}
void noLoadAndReset(){
 using namespace droidsx2::core::ps2; GsClutControl c;
 c.evaluate(makeTex0(0x13U,0x345U,2U)); c.evaluate(makeTex0(0x13U,0x456U,3U));
 for(const std::uint8_t cld:{0U,6U,7U})check(!c.evaluate(makeTex0(0x13U,0x777U,cld)).loads(),"CLD0/6/7 skip");
 for(const std::uint8_t psm:{0x00U,0x02U,0x0AU,0x30U})check(!c.evaluate(makeTex0(psm,0x777U,2U)).loads(),"non-indexed PSM skips");
 check(c.cachedCbp0()==0x345U&&c.cachedCbp1()==0x456U,"ignored writes preserve CBP caches");
 c.reset();check(c.cachedCbp0()==0U&&c.cachedCbp1()==0U,"reset clears CBP caches");
}
}
int main(){indexed();caches();noLoadAndReset();if(failures){std::cerr<<failures<<" CLUT control tests failed.\n";return EXIT_FAILURE;}std::cout<<"CLUT control tests passed.\n";return EXIT_SUCCESS;}
