# Extrait les dessins du menu de la maquette (docs/maquette_menu.webp) vers images_menu.hpp.
# python images_menu.py   (demande Pillow et numpy ; a relancer seulement si la maquette change)
import os
import numpy as np
from PIL import Image,ImageFilter
ici=os.path.dirname(os.path.abspath(__file__));im=Image.open(ici+'/../docs/maquette_menu.webp').convert('RGB')
def grand(b,k,f=Image.LANCZOS):c=im.crop(b);return np.asarray(c.resize((c.width*k,c.height*k),f)).astype(float)
def flou(m,r):return np.asarray(Image.fromarray((m*255).astype('uint8')).filter(ImageFilter.GaussianBlur(r))).astype(float)/255
def rle(a):
    o=[];f=a.ravel();i=0
    while i<len(f):
        j=i
        while j<len(f) and f[j]==f[i] and j-i<255:j+=1
        o+=[j-i,int(f[i])];i=j
    return o
def ecrit(o,nom,v,w,h):o.write(f'inline constexpr int {nom}_L={w},{nom}_H={h};inline constexpr unsigned char {nom}[]={{'+','.join(map(str,v))+'};\n')
with open(ici+'/images_menu.hpp','w',newline='\n') as o:
    o.write('// Fabrique par images_menu.py : ne pas modifier a la main.\n#pragma once\nnamespace boom::ecran {\n')
    # champignon : aplats orange et gris, contours lisses, sans les points parasites
    k=6;a=grand((534,140,611,206),k);r,g,b=a[...,0],a[...,1],a[...,2]
    org=flou(((r>140)&(r-b>70)),7)>.5;gri=flou(((abs(r-b)<30)&(r>75))|org,7)>.5
    bord=lambda m,n:np.asarray(Image.fromarray((m*255).astype('uint8')).filter(ImageFilter.GaussianBlur(n)))>247
    to=flou((r<232)&(r>120)&bord(org,9),3)>.5;tg=flou((r<108)&bord(gri&~org,9),3)>.5
    q=np.zeros(r.shape,'uint8');q[gri]=2;q[org]=1;q[to&org]=3;q[tg&gri&~org]=4
    ys,xs=np.where(q>0);q=q[ys.min():ys.max()+1,xs.min():xs.max()+1];H,W=q.shape
    ecrit(o,'CHAMPIGNON',rle(q),W,H)
    Image.fromarray(np.array([[26,26,26],[255,127,39],[127,127,127],[205,98,28],[96,96,96]],'uint8')[q]).save(ici+'/out_champignon.png')
    # gribouillis des reglages : la clarte sert d'opacite
    a=grand((236,173,286,218),4).mean(2);al=np.clip((a-34)/(140-34),0,1);al=(al*255).astype('uint8');ecrit(o,'GRIBOUILLIS',rle(al//8*8),al.shape[1],al.shape[0]);Image.fromarray(al).save(ici+'/out_gribouillis.png')
    # le personnage du bandeau, detoure du bleu
    k=4;a=grand((234,69,296,108),k,Image.BICUBIC);bl=np.array([0,126,179.]);d=np.abs(a-bl).max(2);al=np.clip((d-22)/45,0,1)
    c=np.clip((a-bl*(1-al[...,None]))/np.maximum(al[...,None],.15),0,255);al[al<.08]=0
    v=np.dstack([c,al*255]).astype('uint8');v[al==0]=0;ecrit(o,'PERSONNAGE',v.ravel().tolist(),v.shape[1],v.shape[0]);Image.fromarray(v,'RGBA').save(ici+'/out_personnage.png')
    o.write('}\n')
