# ground pictures, 1024 each: make_ground.py -- texDir outDir
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from lb import *
D,out=args(); reset()
for o,n,s in(('g_grass','leafy_grass',1024),('g_forest','forest_leaves_02',1024),('g_rock','rock_face_03',1024),('g_gravel','forest_ground_04',1024),('road','asphalt_02',2048)):
    c=load(f'{D}/{n}_col.jpg',(s,s))[...,:3]; a=load(f'{D}/{n}_arm.jpg',(s,s),True)[...,:1]; save(c*(.55+.45*a),f'{out}/{o}.jpg',93); pack(f'{D}/{n}_nor.jpg',f'{D}/{n}_arm.jpg',f'{out}/{o}_n.jpg',(s,s)); print('PR',o,c.mean((0,1)).round(3))
