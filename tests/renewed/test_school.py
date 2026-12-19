"""Portable tests for Signal School's bounded history and fixed-format comparison."""
from host import exercise

exercise(r"""
#include <assert.h>
#include <stdio.h>
#include "applications/main/subghz/helpers/signal_school.h"
int main(void) {
    SchoolTrace t = {0};
    for(unsigned i=1; i<=30; ++i) school_push(&t, i%2, i);
    assert(t.count == 24 && school_pulse(&t, 0) == 7 && school_pulse(&t, 23) == -30);
    assert(!school_pulse(&t,24));
    school_push(&t,true,UINT32_MAX);
    assert(t.count == 0);
    SchoolHistory h = {0};
    for(unsigned i=0; i<6; ++i) {
        school_push(&t,true,i+1);
        school_remember(&h,i,&t);
    }
    assert(!school_lookup(&h,1).count && school_lookup(&h,2).count == 3);
    school_remove(&h,2);
    assert(school_lookup(&h,2).count == 4 && school_lookup(&h,4).count == 6);
    school_remove(&h,4);
    assert(!school_lookup(&h,4).count);
    SchoolReading a = {.hz=433920000, .bits=24, .name="Princeton", .preset="AM650",
                       .fixed=true, .has_data=true};
    SchoolReading b = a;
    a.data[7]=1; b.data[7]=2;
    assert(school_changes(&a,&b)==2);
    b.data[0]=255;
    assert(school_changes(&a,&b)==2);
    a.bits=b.bits=72;
    assert(school_changes(&a,&b)==10);
    b.bits=0;
    assert(!school_compatible(&a,&b));
    b=a; b.hz++;
    assert(!school_compatible(&a,&b));
    b=a; b.preset[0]='F';
    assert(!school_compatible(&a,&b));
    b=a; b.name[0]='Z';
    assert(!school_compatible(&a,&b));
    b=a; b.has_data=false;
    assert(school_changes(&a,&b)==-1);
    a.fixed=b.fixed=false;
    assert(school_changes(&a,&b)==-1);
    puts("Signal School checks passed");
}
""")
