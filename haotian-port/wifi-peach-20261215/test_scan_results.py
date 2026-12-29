"""Compile the actual Apple80211 result writer with synthetic alternating IE lengths."""
import subprocess
import sys
import tempfile
from pathlib import Path
from apply_kernel import scan_results

bsd = Path(sys.argv[1])/'xnu/files/bsd'
source = (bsd/'dev/annibale/annibale_apple80211.c').read_text()
assert scan_results(source) == source
def block(start, end):
    at = source.index(start)
    return source[at:source.index(end, at)]

code = r'''
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/annibale_sta.h>
#define user_addr_t void *
#undef USER_ADDR_NULL
struct apple80211req { unsigned req_type, req_len; void *req_data; };
#define USER_ADDR_NULL NULL
#define kalloc_data(n,flag) calloc(1,n)
#define kfree_data(p,n) free(p)
#define copyin(a,b,n) (memcpy(b,a,n),0)
#define copyout(a,b,n) (memcpy(b,a,n),0)
#define bzero(p,n) memset(p,0,n)
#define lck_mtx_lock(x) ((void)0)
#define lck_mtx_unlock(x) ((void)0)
#define NSEC_PER_MSEC 1000000ULL
#define absolutetime_to_nanoseconds(t,p) (*(p)=1000000000ULL)
static unsigned device;
#define mhi_pcie_radio_device() device
''' + block('#define CHANNEL_20MHZ','/* SUPPORTED_CHANNELS') + block('struct apple80211_scan_result {','/* ASSOCIATE') + block('static struct {\n\tuser_addr_t data;', 'static uint32_t join_result') + block('static unsigned\nchannel_number', 'static unsigned\nchannel_frequency') + block('static void\nchannel_fill', '/* ---- get ') + r'''
static unsigned read_one(unsigned reader,unsigned index,unsigned len) {
    struct apple80211req req={11,2272,result_readers[reader].data};
    struct annibale_sta_bss bss={.frequency=2412,.elements_length=len};
    bss.elements[0]=48; bss.elements[1]=len-2;
    result_readers[reader].next=index+1;
    assert(!give_network(&req,&bss,reader,index));
    struct apple80211_scan_result *out=req.req_data;
    if(out->elements_length) assert(!memcmp(out->elements,bss.elements,len));
    return out->elements_length;
}
int main(void) {
    struct apple80211_scan_result *a=calloc(1,2272), *b=calloc(1,2272);
    result_readers[0].data=a; result_readers[1].data=b;
    a->elements_length=2048; b->elements_length=32; device=0x110e;
    assert(read_one(0,0,24)==24 && read_one(1,0,12)==12);
    unsigned second=read_one(0,1,140), third=read_one(0,2,60);
    assert(!read_one(1,1,48));
    if(second!=140 || third!=60) return 42;
    assert(read_one(1,2,30)==30);
    a->elements_length=10; assert(!read_one(0,0,48));
    device=0x1107; a->elements_length=1024;
    assert(read_one(0,0,24)==24 && !read_one(0,1,140));
    free(a); free(b); return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/'results'
    for regression in (False,True):
        test = code.replace('if (index && room ==', 'if (index == 999 && room ==') if regression else code
        subprocess.run(['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-I',bsd,'-x','c','-','-o',exe],input=test,text=True,check=True)
        assert subprocess.run([exe]).returncode == (42 if regression else 0)
print('PASS: 2272-byte reuse, independent reader limits, fresh scan, K90 and regression')
