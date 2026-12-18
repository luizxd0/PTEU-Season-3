from build import *
for kind in ('login','game','client'):
    root=here/('load-'+kind)
    root.mkdir(exist_ok=True)
    src=here/(kind+'.dll')
    img=Image(src.read_bytes())
    pack_into('<I',img.data,img.optional+16,0)
    # Remove TLS callbacks from the test copy only. The test loader uses stubs for engine functions.
    pack_into('<II',img.data,img.optional+96+8*9,0,0)
    (root/INPUTS[kind].name).write_bytes(img.data)

