#pragma once
#include "base.hpp"
#include <cerrno>

namespace pg {
enum class SaveIssue{None,State,Access,Full,Verify,Write,Changed};
struct FileFault {
 const char* stage=nullptr;
 int code=0;
 u32 bytes=0;
};
namespace saveio {
// Report a full device only for an explicit ENOSPC. The Vita I/O driver
// returns negative SCE error codes. The desktop backend returns -errno.
inline SaveIssue classify(int code){
 if(u32(code)==0x8001001cu||code==-ENOSPC)return SaveIssue::Full;
 switch(u32(code)){
  case 0x80010001u:case 0x80010002u:case 0x8001000du:
  case 0x80010014u:case 0x80010015u:case 0x8001001eu:return SaveIssue::Access;
 }
 if(u32(code)==0x80010010u||code==-EBUSY)return SaveIssue::Access;
 if(code==-EACCES||code==-EROFS||code==-EPERM||code==-ENOENT||code==-EISDIR||code==-ENOTDIR)return SaveIssue::Access;
 return SaveIssue::Write;
}
// Some cards remain busy longer than the short read retries. Only
// failures before the first byte and readback use the longer window.
// Never treat an explicit full or read-only filesystem as temporary.
inline bool transient(int code){
 switch(u32(code)){
  case 0x80010002u:case 0x80010005u:case 0x80010009u:case 0x8001000du:
  case 0x80010010u:case 0x80010013u:case 0x80010018u:return true;
 }
 return code==-ENOENT||code==-EIO||code==-EBADF||code==-EACCES||
        code==-EBUSY||code==-EMFILE||code==-EAGAIN||code==-EINTR;
}
template<size_t N>
inline void describeSpace(char (&out)[N],int rc,u64 total,u64 available){
 if(rc>=0&&total&&available<=total)
  snprintf(out,N,"free=%llu total=%llu",(unsigned long long)available,(unsigned long long)total);
 else snprintf(out,N,"free=? total=? query=0x%08x",u32(rc));
}
// A journal slot has a fixed length. Reuse its allocation on an update
// instead of freeing and allocating clusters at every checkpoint. The
// active slot is never the target. Older shorter records can grow, but
// oversized corrupt records must be shortened to pass exact readback.
template<class Target>
bool writeExact(Target& file,const u8* data,u32 size,bool reuse,FileFault& fault){
 fault={};
 u32 written=0;
 auto fail=[&](const char* stage,int code,bool opened){
  fault={stage,code,written};
  if(opened)file.close(); // keep the first failure if close fails too
  return false;
 };
 if(!data||!size)return fail("write",0,false);
 int rc=file.open(!reuse);
 if(rc<0)return fail("open",rc,false);
 if(reuse){
  const int64_t length=file.seekEnd();
  if(length<0)return fail("length",int(length),true);
  if(length>size){
   rc=file.close();
   if(rc<0)return fail("close",rc,false);
   rc=file.open(true);
   if(rc<0)return fail("open",rc,false);
  }else if(length>0){
   rc=file.seekStart();
   if(rc<0)return fail("seek",rc,true);
  }
 }
 while(written<size){
  const int n=file.put(data+written,size-written);
  if(n<=0||u32(n)>size-written)return fail("write",n<0?n:0,true);
  written+=u32(n);
 }
 rc=file.flush();
 if(rc<0)return fail("flush",rc,true);
 rc=file.close();
 if(rc<0)return fail("close",rc,false);
 return true;
}
bool writeJournal(const string& path,const void* ptr,u32 size,FileFault& fault);
}
}
