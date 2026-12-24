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
def lit(a,n):
    for _,vs,va,rs,rp in S:
        if va<=a<va+rs: return d[a-va+rp:a-va+rp+n]
# la manette virtuelle de SDL : chaque fonction publique appelle-t-elle la bonne fonction du pilote ?
for n,a,b in (('attache',0x14704B0,0x154E250),('detache',0x1470580,0x154E8E0),('axe',0x1470780,0x154E950),('bouton',0x1470B50,0x154EAD0)):
    c=lit(a,0x100); v=c[0] in (0x41,0x55,0x56) and a%16==0 and any(c[i]==0xE8 and a+i+5+struct.unpack_from('<i',c,i+1)[0]==b for i in range(len(c)-5)); ok&=v; print('OK ' if v else 'NON',': manette',n)
v=b'\x81\x3e\x87\x00\x00\x00' in lit(0x154E250,0x40) or b'\x83\x3e' in lit(0x154E250,0x40); ok&=v; print('OK ' if v else 'NON',': manette, taille de la fiche (0x88)')
v=lit(0x151768D,7)==b'\x48\x8b\x43\x48\xf6\xc4\x80'; ok&=v; print('OK ' if v else 'NON',': laser, souris capturee (fenetre +0x48, bit 0x8000)')
print('ACCROCHES BONNES' if ok else 'ECHEC')
