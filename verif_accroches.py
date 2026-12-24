# Chaque accroche de socle.cpp tombe-t-elle sur le bon appel du vrai jeu, et le decor est-il dans la meme boucle que la camera ?
import struct, sys
if len(sys.argv)<2: sys.exit('usage : python verif_accroches.py "...\\Dirt Town\\dirttown.exe"')
d=open(sys.argv[1],'rb').read(); pe=struct.unpack_from('<I',d,60)[0]; o=pe+24+struct.unpack_from('<H',d,pe+20)[0]
S=[struct.unpack_from('<8sIIII',d,o+40*i) for i in range(struct.unpack_from('<H',d,pe+6)[0])]
def appel(a):
    for _,vs,va,rs,rp in S:
        if va<=a<va+rs:
            p=a-va+rp; return a+5+struct.unpack_from('<i',d,p+1)[0] if d[p]==0xE8 else None
ok=True
for n,a,b in (('camera',0x973FA7,0x946BB0),('scene',0x93A0C8,0xCB3B30),('passe',0x9A436F,0x1435D60),('jauges',0x9A438A,0x1904F50),('range',0x9A40D1,0x13C7070),('taille',0x9A4215,0xC7B910),('attente',0x9739E9,0x13C72B0),('menu',0x9855E0,0x9456C0),('affiche (boucle de jeu)',0x97526E,0x9A3FD0)):
    v=appel(a)==b; ok&=v; print('OK ' if v else 'NON',': accroche',n)
print('ACCROCHES BONNES' if ok else 'ECHEC')
