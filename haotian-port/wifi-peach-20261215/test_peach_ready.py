"""Exercise generated MHI code against a mock register file and real BHI state machine."""
from pathlib import Path
import subprocess
import sys
import tempfile

from apply_kernel import firmware

directory = Path(sys.argv[1]) / 'xnu/files/bsd/dev/mhi'
source = firmware((directory / 'mhi_pcie_fw.c').read_text())
assert firmware(source) == source
assert source.index('rddm_prepare(boot.bhie)') < source.index('phase = mhi_boot_begin(')
assert 'if (phase == MhiDone && mhi_pcie_radio_device() != 0x110e)' in source
assert source.count('active_rings * CTX') == 3
assert source.count('peach_bw_poll();') == 3
contexts = source[source.index('#define CTX '):source.index("/* the host's half of the event rings")]
prepare = source[source.index('#define BHIE_RXVECADDR_LOW'):source.index('/* at SYS_ERR,')]
collect = source[source.index('static void\nrddm_collect(void)'):].split('\n}',1)[0]+'\n}\n'
early = source[source.index('\tif (mhi_pcie_radio_device() == 0x110e) {\n\t\tif (boot.bhie'):source.index('\tmhi_pcie_pause("step 7: the boot loader through BHI')]
code = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "mhi_boot.h"
#define BAR_MAP 4096u
#define SEGMENT (512u << 10)
#define __builtin_arm_dsb(n) ((void)(n))
static void mock_log(const char *fmt, ...) { (void)fmt; }
#define printf mock_log
#define kvtophys(x) (x)
static uint32_t regs[1024], device, bw, notify, dump, writes, rx_order, tx_order;
static const unsigned bar = 0;
static uint8_t storage[32768], ram[0x780000];
static MhiBhieEntry table[256];
static uint32_t mhi_pcie_radio_device(void) { return device; }
static int PE_parse_boot_argn(const char *key,void *out,unsigned size) {
    assert(size == 4);
    uint32_t value = !strcmp(key,"pcie_er2") ? bw : !strcmp(key,"pcie_notify") ? notify :
        !strcmp(key,"pcie_rddm") ? dump : 0;
    memcpy(out,&value,4); return value != 0;
}
static uint32_t rd(unsigned offset) { assert(offset<4096 && !(offset&3)); return regs[offset/4]; }
static void wr(unsigned offset,uint32_t value) {
    assert(offset<4096 && !(offset&3)); regs[offset/4]=value; writes++;
    if(offset==0x224+0x70) rx_order=writes;
    if(offset==0x100+MHI_BHI_IMGTXDB) tx_order=writes;
}
static uint32_t read_reg(void *ctx,uint32_t offset) { (void)ctx; return rd(offset); }
static void write_reg(void *ctx,uint32_t offset,uint32_t value) { (void)ctx; wr(offset,value); }
static void *dma_alloc(uint64_t size,uint64_t *addr) {
    if(size==sizeof(ram)) { *addr=0xc0000000; return ram; }
    assert(size==sizeof(table)); *addr=0xc0800000; return table;
}
typedef uintptr_t vm_offset_t;
static unsigned copied;
static uint8_t staged[sizeof(ram)];
#define KERN_SUCCESS 0
#define round_page(n) (n)
#define kmem_alloc_contig(map,ptr,n,...) (copied=(n), *(ptr)=(uintptr_t)staged, 0)
static void ms(unsigned n) { (void)n; }
''' + contexts + prepare + collect + r'''
static bool start(MhiBoot boot) {
''' + early + r'''
    return mhi_boot_begin(&boot,0,0xc1000000,SEGMENT,0xc2000000,208,10)==MhiSblLoading;
}
int main(void) {
    ctx_va=storage; ctx_pa=0xcbf88000;
    wr(0x18,0x300); wr(0x20,0x700); wr(0x24,0xc00);
    wr(0xc00,(3u<<24)|(0xc10u<<12)); wr(0xc10,6u<<24);
    wr(MHI_BHIOFF,0x100); wr(MHI_BHIEOFF,0x224);
    MhiIo io={read_reg,write_reg,NULL,BAR_MAP}; MhiBoot boot;
    assert(mhi_boot_open(&boot,&io)==0);
    device=0x1107; dump=bw=notify=1;
    assert(start(boot) && !rx_order && peach_ready_config() && active_rings==2);
    assert(!rd(0xc04) && !rd(0xc14));
    device=0x110e; dump=bw=notify=0;
    assert(start(boot) && !rx_order && peach_ready_config() && active_rings==2);
    dump=1; assert(start(boot) && rx_order && rx_order<tx_order);
    assert(rd(0x224+0x68)==0xf0 && rd(0x224+0x60)==0xc0800000);
    for(unsigned index=0;index<15;index++) {
        assert(table[index].address==0xc0000000u+index*SEGMENT && table[index].size==SEGMENT);
    }
    ram[0]=42; staged[sizeof(ram)-1]=1;
    wr(0x224+0x78,0x80000001); rddm_collect(); assert(!copied);
    wr(0x224+0x78,0x80000000|rddm.seq); rddm_collect();
    assert(copied==sizeof(ram) && !memcmp(staged,ram,sizeof(ram)));
    notify=1; assert(peach_ready_config() && active_rings==2);
    assert(rd(0xc14)==0x8000007c && !rd(0xc04));
    notify=0; wr(0xc14,0); bw=1; assert(peach_ready_config());
    assert(active_rings==3 && rd(0x10)==0x30000 && rd(0xc04)==0xfd100000 && !rd(0xc14));
    assert(rd(0x68)==ctx_pa+(CHANNELS+3)*CTX && cmd_pa>=ev_pa[2]+512);
    uint8_t *context=storage+(CHANNELS+2)*CTX;
    uint8_t *ring=storage+(ev_pa[2]-ctx_pa);
    assert(context[8]==1 && ev_len[2]==512 && !(ev_pa[2]%512));
    unsigned before=writes; peach_bw_poll(); assert(before==writes);
    uint64_t rp=ev_pa[2]+1; memcpy(context+28,&rp,8); peach_bw_poll(); assert(before==writes);
    for(unsigned index=0; index<33; index++) {
        uint32_t words[]={0,0,index<<8,0x00500000};
        memcpy(ring+(index%32)*16,words,16);
        rp=ev_pa[2]+((index+1)%32)*16; memcpy(context+28,&rp,8);
        peach_bw_poll(); assert(rd(0x6f0)==(0xf00u|index) && rd(0x710)==ev_pa[2]+(index%32)*16);
        before=writes; peach_bw_poll(); assert(before==writes);
    }
    wr(0x48,0xff05); rp+=16; memcpy(context+28,&rp,8);
    before=writes; peach_bw_poll(); assert(before==writes);
    wr(0x24,0xc10); wr(0xc10,(6u<<24)|(0xc10u<<12)); before=writes;
    assert(!peach_ready_config() && writes==before);
    wr(0x24,0xfffffffc); assert(!peach_ready_config());
    wr(0x18,0xfffffff8); assert(!peach_ready_config());
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / 'ready'
    subprocess.run(['clang','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                    '-I', directory, directory / 'mhi_boot.c','-x','c','-','-o',binary],input=code,text=True,check=True)
    subprocess.run([binary],check=True)
print('PASS: RDDM before BHI, 15 vectors, ER2 wrap/NACK, notification, invalid MMIO, legacy defaults')
