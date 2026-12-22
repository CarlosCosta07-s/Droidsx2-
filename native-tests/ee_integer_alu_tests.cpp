#include "droidsx2/core/ps2/ee_integer_alu.hpp"
#include <cstdint>
#include <iostream>
#include <limits>
namespace {
int failures=0;
void check(bool ok,const char* message){if(!ok){++failures;std::cerr<<"[FAIL] "<<message<<'\n';}}
void arithmetic(){using droidsx2::core::ps2::EeIntegerAlu;check(EeIntegerAlu::addUnsigned(std::numeric_limits<std::uint64_t>::max(),1U)==0U,"DADDU wraps at 64 bits");check(EeIntegerAlu::subtractUnsigned(0U,1U)==std::numeric_limits<std::uint64_t>::max(),"DSUBU wraps at 64 bits");}
void logical(){using droidsx2::core::ps2::EeIntegerAlu;constexpr std::uint64_t a=0xF0F00FF0A55AA55AULL,b=0x0FF00FF05AA55AA5ULL;check(EeIntegerAlu::bitAnd(a,b)==0x00F00FF000000000ULL,"AND result");check(EeIntegerAlu::bitOr(a,b)==0xFFF00FF0FFFFFFFFULL,"OR result");check(EeIntegerAlu::bitXor(a,b)==0xFF000000FFFFFFFFULL,"XOR result");check(EeIntegerAlu::bitNor(a,b)==0x000FF00F00000000ULL,"NOR result");}
void immediates(){using droidsx2::core::ps2::EeIntegerAlu;check(EeIntegerAlu::addImmediateUnsigned(0x10U,0xFFF0U)==0U,"DADDIU negative immediate");check(EeIntegerAlu::addImmediateUnsigned(0U,0x8000U)==0xFFFFFFFFFFFF8000ULL,"DADDIU sign boundary");check(EeIntegerAlu::andImmediate(0xFFFFFFFFFFFFFFFFULL,0x8001U)==0x8001U,"ANDI zero extension");check(EeIntegerAlu::orImmediate(0x1234000000000000ULL,0x8001U)==0x1234000000008001ULL,"ORI result");check(EeIntegerAlu::xorImmediate(0x1234000000000000ULL,0xFFFFU)==0x123400000000FFFFULL,"XORI result");check(EeIntegerAlu::loadUpperImmediate(0xBFC0U)==0xFFFFFFFFBFC00000ULL,"LUI sign extension");check(EeIntegerAlu::loadUpperImmediate(0x1234U)==0x12340000ULL,"LUI positive immediate");}
}
int main(){arithmetic();logical();immediates();if(failures){std::cerr<<failures<<" EE integer ALU test(s) failed.\n";return 1;}std::cout<<"All Droidsx2 EE integer ALU tests passed.\n";return 0;}
