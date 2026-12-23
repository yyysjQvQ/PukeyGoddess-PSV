#pragma once
#include "gxm_memory.hpp"
// Pure range checks, including invalid cases, without making unsafe calls to GXM.
static bool gxmRangeSelfTest(){
 gpucheck::Memory m;
 if(m.map(0,32,1)||m.map(0x1000,0,1)||m.map(0xfffffff0,17,1))return false;
 if(!m.map(0x1000,0x100,1)||!m.map(0x1100,0x100,3)||!m.map(0x1300,0x20,2))return false;
 if(m.map(0x1000,1,1)||m.map(0xffc,8,1)||m.map(0x1180,0x200,1)||m.map(0x11f0,32,1))return false;
 auto token=m.binding(0x1000);
 if(!token||m.binding(0x10ff)!=token||m.binding(0x1100)==token||m.binding(0xfff))return false;
 if(!m.read(0x1000,0x100,0,token)||!m.read(0x10ff,1,0,token))return false;
 if(m.read(0x10ff,2,0)||m.read(0x1000,0,0)||m.read(0x1200,1,0)||m.read(0x1300,1,0))return false;
 if(m.read(0x1080,0xffffffff,0)||m.read(0x1100,0x10,0,token))return false;
 if(m.unmap(0x1001,1)||m.unmap(0x1000,0)||!m.unmap(0x1000,1)||m.unmap(0x1000,1))return false;
 if(!m.map(0x1000,0x100,3)||m.read(0x1000,1,2,token)||!m.read(0x1000,1,2))return false;
 if(m.unmap(0x1000,2)||!m.unmap(0x1000,3)||!m.unmap(0x1300,3)||!m.unmap(0x1100,3))return false;
 if(!m.map(0xfffffff0,16,1)||!m.read(0xffffffff,1,3)||m.read(0xffffffff,2,3))return false;
 return m.unmap(0xfffffff0,4)&&m.size()==0;
}
