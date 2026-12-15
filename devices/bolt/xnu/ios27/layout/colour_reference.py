"""Compare the guest transfer functions to the local Mac's Core Graphics."""
from pathlib import Path
import subprocess
import sys

WRAPPER = r"""
#include <string.h>
#define REQUIRE(x) do { if(!(x)) return 0; } while(0)
const unsigned char *lab_colour_name, *lab_hash_receiver;
#include "extended_srgb.h"
int suite(void) { return colour_handoff(lab_colour_name) && colour_finish(); }
void drop_space(LabExtendedSRGB *s) { colour_release(s); }
"""


def reference(stage):
    import ctypes as c
    output = stage/'host-colour.dylib'
    if output.exists():
        raise FileExistsError(output)
    includes = Path(__file__).resolve().parent/'libkernel/libs'
    subprocess.run(['/usr/bin/clang','-O2','-dynamiclib','-I',includes,'-x','c','-','-o',output],
                   input=WRAPPER.encode(),check=True)
    local = c.CDLL(str(output))
    cg = c.CDLL('/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics')
    ptr, vector, channel = c.c_void_p, c.c_double*4, c.POINTER(c.c_double)

    def bind(lib,name,result,*args):
        fn = getattr(lib,name)
        fn.restype,fn.argtypes = result,args
        return fn

    make = bind(cg,'CGColorSpaceCreateWithName',ptr,ptr)
    extended = bind(cg,'CGColorSpaceUsesExtendedRange',c.c_bool,ptr)
    create = bind(cg,'CGColorCreate',ptr,ptr,channel)
    match = bind(cg,'CGColorCreateCopyByMatchingToColorSpace',ptr,ptr,c.c_int,ptr,ptr)
    channels = bind(cg,'CGColorGetComponents',channel,ptr)
    release = bind(cg,'CGColorRelease',None,ptr)
    drop = bind(cg,'CGColorSpaceRelease',None,ptr)
    new = bind(local,'lab_create_extended_srgb',ptr,ptr)
    transform = bind(local,'lab_extended_transform',c.c_bool,ptr,channel,channel,c.c_bool)
    dispose = bind(local,'drop_space',None,ptr)
    names = [ptr.in_dll(cg,'kCGColorSpace'+key).value
             for key in ('ExtendedSRGB','ExtendedLinearSRGB','SRGB')]
    ptr.in_dll(local,'lab_colour_name').value = names[0]
    ptr.in_dll(local,'lab_hash_receiver').value = names[2]
    assert bind(local,'suite',c.c_int)() == 1
    assert not new(names[1]) and not new(names[2]) and not new(None)
    ext,linear,standard = map(make,names)
    space = new(names[0])
    try:
        assert space and ext and linear and standard
        assert extended(ext) and extended(linear) and not extended(standard)
        print('PASS name, lifetime, signed breakpoints and malformed input tests')
        for decode,src,dst in ((True,ext,linear),(False,linear,ext)):
            largest = 0
            knee = 0.04045 if decode else 0.0031308
            values = [i/256 for i in range(-512,513)]
            values.extend(sign*(knee+d) for sign in (-1,1) for d in (-1e-8,0,1e-8))
            for x in values:
                sample = vector(x,-x,x/8,0.625)
                out = vector()
                assert transform(space,sample,out,decode)
                color = create(src,sample)
                assert color
                result = match(dst,1,color,None)
                try:
                    assert result
                    expected = channels(result)[:4]
                    assert expected[3] == out[3] == sample[3]
                    delta = max(abs(a-b) for a,b in zip(out,expected))
                    assert delta < 2e-6,(x,expected,list(out))
                    largest = max(largest,delta)
                finally:
                    if result: release(result)
                    release(color)
            print('PASS', 'decode' if decode else 'encode', len(values),
                  'RGBA samples, max absolute error',largest)
    finally:
        if space: dispose(space)
        for handle in (ext,linear,standard):
            if handle: drop(handle)


if __name__=='__main__':
    if not __debug__: raise RuntimeError('Assertions required')
    reference(Path(sys.argv[1]).resolve())
