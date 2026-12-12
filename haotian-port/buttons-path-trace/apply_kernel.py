"""Bounded RAM log probes only; no new hardware configuration or helper changes."""
import hashlib
import json
from pathlib import Path
import sys

def once(text,old,new):
    assert text.count(old)==1, f'Unexpected source anchor: {old[:70]!r}'
    return text.replace(old,new,1)

def buttons(text):
    assert 'haotian_buttons_trace' not in text
    anchor='static bool leaving;'
    text=once(text,anchor,anchor+'\nstatic uint32_t haotian_buttons_trace;\nextern void annibale_tl(const char *, ...) __printflike(1, 2);')
    anchor='/* "12.345 s (08:13:05.918 UTC)": since boot as in the log\'s own stamps, and as the daemons\' lines have it */'
    helpers='''/* Bounded direct RAM logs avoid relying on the truncated console buffer. */
static void
haotian_button_stage(unsigned stage, const struct button *b, bool down)
{
    static unsigned count;
    if (haotian_buttons_trace && count++ < 128) {
        annibale_tl("buttonpath: stage=%u key=%u down=%u ticks=%llu\\n",
            stage, b->record, down, mach_absolute_time());
    }
}

static void
haotian_button_raw(unsigned source, uint8_t value)
{
    static uint8_t last[2];
    static bool seen[2];
    static unsigned count;
    if (!haotian_buttons_trace || source >= 2) return;
    if ((!seen[source] || last[source] != value) && count++ < 128) {
        annibale_tl("buttonpath: raw source=%u value=%02x ticks=%llu\\n",
            source, value, mach_absolute_time());
    }
    last[source] = value;
    seen[source] = true;
}

'''
    text=once(text,anchor,helpers+anchor)
    text=once(text,'\tnow_text(when, sizeof(when), now);','\thaotian_button_stage(0, b, pressed);\n\tnow_text(when, sizeof(when), now);')
    anchor='\tannibale_touch_post(pressed ? ANNIBALE_BUTTON_DOWN : ANNIBALE_BUTTON_UP, b->record, 0, 0);'
    text=once(text,anchor,'\thaotian_button_stage(1, b, pressed);\n'+anchor+'\n\thaotian_button_stage(2, b, pressed);')
    text=once(text,'\t\t\tbutton_look(&power, status & PON_KPDPWR);','\t\t\thaotian_button_raw(0, status);\n\t\t\tbutton_look(&power, status & PON_KPDPWR);')
    text=once(text,'\t\t\tbutton_look(&volume_up, !(status & GPIO_LEVEL));','\t\t\thaotian_button_raw(1, status);\n\t\t\tbutton_look(&volume_up, !(status & GPIO_LEVEL));')
    text=once(text,'\tPE_parse_boot_argn("buttons_hv_steps", &steps, sizeof(steps));','\tPE_parse_boot_argn("buttons_trace", &haotian_buttons_trace, sizeof(haotian_buttons_trace));\n\tPE_parse_boot_argn("buttons_hv_steps", &steps, sizeof(steps));')
    return text

def input_queue(text):
    assert 'haotian_queue_trace' not in text
    anchor='static uint64_t screen_touched;'
    # This declaration carries an upstream explanatory comment.
    assert text.count(anchor)==1
    at=text.index('\n',text.index(anchor))+1
    helper='''
static uint32_t haotian_queue_trace;
static unsigned haotian_queue_trace_count;
static void
haotian_trace_queue(unsigned stage, uint32_t type, uint32_t key, int error)
{
    if (haotian_queue_trace && (type == ANNIBALE_BUTTON_DOWN || type == ANNIBALE_BUTTON_UP) &&
        __atomic_fetch_add(&haotian_queue_trace_count, 1, __ATOMIC_RELAXED) < 256) {
        annibale_tl("buttonqueue: stage=%u type=%u key=%u head=%u tail=%u error=%d ticks=%llu\\n",
            stage, type, key, __atomic_load_n(&touch_head, __ATOMIC_RELAXED),
            __atomic_load_n(&touch_tail, __ATOMIC_RELAXED), error, mach_absolute_time());
    }
}
'''
    text=text[:at]+helper+text[at:]
    text=once(text,'\tstruct annibale_touch *t;\n\n\tlck_mtx_lock(&touch_lock);','\tstruct annibale_touch *t;\n\n\thaotian_trace_queue(0, type, finger, 0);\n\tlck_mtx_lock(&touch_lock);\n\thaotian_trace_queue(1, type, finger, 0);')
    text=once(text,'\tlck_mtx_unlock(&touch_lock);\n\twakeup(&touch_queue);\n\tannibale_cpufreq_touch();','\tlck_mtx_unlock(&touch_lock);\n\thaotian_trace_queue(2, type, finger, 0);\n\twakeup(&touch_queue);\n\thaotian_trace_queue(3, type, finger, 0);\n\tannibale_cpufreq_touch();\n\thaotian_trace_queue(4, type, finger, 0);')
    text=once(text,'\t\terror = uiomove((caddr_t)&t, sizeof(t), uio);\n\t\tlck_mtx_lock(&touch_lock);','\t\thaotian_trace_queue(5, t.type, t.finger, 0);\n\t\terror = uiomove((caddr_t)&t, sizeof(t), uio);\n\t\thaotian_trace_queue(6, t.type, t.finger, error);\n\t\tlck_mtx_lock(&touch_lock);')
    text=once(text,'\t(void)annibale_platform_is_annibale();','\tPE_parse_boot_argn("buttons_trace", &haotian_queue_trace, sizeof(haotian_queue_trace));\n\t(void)annibale_platform_is_annibale();')
    return text

def main():
    root=Path(sys.argv[1]).resolve()
    changes=[]
    for tree in ('xnu/files','xnu-src/xnu-12377.121.6'):
        for name,transform in [('annibale_buttons.c',buttons),('annibale_input.c',input_queue)]:
            p=root/tree/'bsd/dev/annibale'/name
            before=p.read_text()
            changes.append((p,before,transform(before)))
    for p,before,after in changes:
        p.write_text(after)
        print(json.dumps({'path':str(p),'before_sha256':hashlib.sha256(before.encode()).hexdigest(),'after_sha256':hashlib.sha256(after.encode()).hexdigest()}))

if __name__=='__main__':main()
