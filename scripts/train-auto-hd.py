"""Train the small luminance residual network used by Auto HD.
Only synthetic patches are used. Requires numpy. Run from the repo root.
"""
import os
os.environ["OPENBLAS_NUM_THREADS"] = "1"
import numpy as np
from pathlib import Path

rng = np.random.default_rng(27391)
def examples(n):
    # 3x3 input samples at 2x resolution. Draw gradients, overlapping
    # antialiased edges, strokes, periodic patterns and fine grain.
    def sample(a=0, b=1):
        return rng.uniform(a, b, (n, 1, 1)).astype("f")
    t = np.arange(6, dtype="f") - 2.5
    x, y = t[None,None,:], t[None,:,None]
    hi = sample(.12, .88) + x * sample(-.07,.07) + y * sample(-.07,.07)
    for i in range(3):
        theta = sample(0, 6.283185)
        pos = x*np.sin(theta) + y*np.cos(theta) + sample(-2.6,2.6)
        edge = np.where(sample() < .4, np.abs(pos)-sample(.45,2), pos)
        signal = np.tanh(edge * sample(.5,5))
        signal = np.where(sample() < .23,np.sin(pos * sample(.25,1.85)),signal)
        hi += signal * sample(-.48,.48) / (i+1)
    hi += rng.standard_normal(hi.shape, dtype='f')*sample(0,.045)
    hi = np.clip(hi,0,1)
    lo = hi.reshape(n,3,2,3,2).mean((2,4))
    lo += rng.standard_normal(lo.shape,dtype='f')*sample(0,.02)
    lo = np.clip(lo,0,1).reshape(n,9)
    patch = np.delete(lo-lo[:,4:5],4,axis=1)
    bilinear = lo[:,4:5]+(.1875*(patch[:,[1,1,6,6]]+patch[:,[3,4,3,4]])+
                          .0625*patch[:,[0,2,5,7]])
    target = hi[:,2:4,2:4].reshape(n,4)-bilinear
    return patch,target

def weights(shape):
    return rng.normal(0,.24,shape).astype("f")
w, b, v = weights((8,16)), np.zeros(16,'f'), weights((16,4))
params=[w,b,v]
m=[np.zeros_like(p) for p in params]
s=[np.zeros_like(p) for p in params]
def relu(x):
    return np.maximum(x,0)

xt,yt = examples(16384)
for step in range(1,8001):
    if step%128 == 1:
        xs,ys=examples(32768)
    sl = slice(((step-1)%128)*256,((step-1)%128+1)*256)
    x,y = xs[sl],ys[sl]
    a=relu(x@w+b)
    err=(a-relu(b))@v-y  # subtract the response on flat fields
    delta=np.clip(err,-.12,.12)
    g=delta@v.T
    dz=g*(a>0)
    grads=[x.T@dz, dz.sum(0)-g.sum(0)*(b>0),(a-relu(b)).T@delta]
    rate=.005 if step<4800 else .001 if step<7200 else .00025
    for i,p in enumerate(params):
        m[i]=.9*m[i]+.1*grads[i]
        s[i]=.999*s[i]+.001*grads[i]**2
        p-=rate*m[i]/(np.sqrt(s[i])+1.e-7)
    if step%2000==0:
        e=(relu(xt@w+b)-relu(b))@v-yt
        print(step,"validation PSNR bilinear / model", -10*np.log10(np.mean(yt**2)),
              -10*np.log10(np.mean(e**2)),flush=True)
assert np.mean(e**2) < np.mean(yt**2)*.92
dest=Path("external/ReXGlue/include/rex/graphics/pipeline/texture/auto_hd_weights.h")
with dest.open("w",encoding="ascii",newline="\n") as out:
    out.write("""// Original weights from scripts/train-auto-hd.py. Synthetic data only.
// Input: eight neighbour luminance differences. Outputs: four subpixels.
#pragma once
namespace rex::graphics::auto_hd {
""")
    for key,arr in [('Input',w),('Bias',b[None,:]*255),('Output',v.T),('Offset',(-relu(b)@v)[None,:]*255)]:
        out.write(f"alignas(16) inline constexpr float k{key}[{arr.shape[0]}][{arr.shape[1]}] = {{\n")
        for row in arr:
            out.write('    {'+', '.join(f'{val:.8e}f' for val in row)+'},\n')
        out.write('};\n')
    out.write('}  // namespace rex::graphics::auto_hd\n')
