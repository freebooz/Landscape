import bpy, numpy as np
from pathlib import Path
from hashlib import sha256
wild=Path(__file__).resolve().parent
folder=wild.parents[1]/'Saved'/'AndroidBuild'/'Wild'
for row in (wild/'SHA256SUMS').read_text().splitlines():
    digest,file=row.split()
    assert sha256((wild/file).read_bytes()).hexdigest()==digest
    name=Path(file).stem
    img=bpy.data.images.load(str(folder/('T_'+name+'.exr')))
    w,h=img.size
    f=np.empty(w*h*4,dtype=np.float32)
    img.pixels.foreach_get(f)
    atlas=f.reshape(h,w,4)[::-1,:,:3]
    rest=np.loadtxt(folder/(name+'.csv'),delimiter=',')[:,:3]
    expected=np.load(folder/(name+'.npz'))['p']*100*np.array([1,-1,1])
    assert np.isfinite(atlas).all() and np.any(atlas<0) and np.any(atlas>0)
    assert np.max(abs(atlas[::128]))<1.e-5
    ids=np.arange(len(rest))
    # A sample of checkpoints from all clips, matched by rest XYZ.
    match={tuple(np.round(r,2)):i for i,r in enumerate(expected[0])}
    sel=[(i,match[tuple(np.round(r,2))]) for i,r in enumerate(rest) if tuple(np.round(r,2)) in match]
    assert len(sel)>.98*len(rest)
    i,j=np.array(sel).T
    delta=0.
    for k,frame in enumerate([0,42,76,110]):
        pose=rest[i]+atlas[(i//w)*128+frame,i%w,:]
        dst=np.linalg.norm(pose-expected[k,j],axis=1)
        delta=max(delta,np.percentile(dst,99))
    print(name,'checkpoints',4*len(i),'P99 cm',round(delta,6))
    assert delta<.1
