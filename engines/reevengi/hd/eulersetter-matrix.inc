 case 0: // Original0078D53F
  xmm0=scalar(e[0]); // 0078D53F movss xmm0, dword ptr [edi]
  xmm1=scalar(e[1]); // 0078D543 movss xmm1, dword ptr [edi + 4]
  xmm0=packedXY(e[0],e[1],backend); // 0078D548 call 0xc00970
  xmm1=xmm0; // 0078D54D movaps xmm1, xmm0
  xmm1=shuffle(xmm1,xmm0,0xe); // 0078D550 shufps xmm1, xmm0, 0xe
  store(&t[8],xmm0); // 0078D554 movups xmmword ptr [esp + 0x20], xmm0
  xmm0=scalar(e[2]); // 0078D559 movss xmm0, dword ptr [edi + 8]
  store(&t[24],xmm1); // 0078D55E movups xmmword ptr [esp + 0x60], xmm1
  xmm0=scalarPair(e[2],backend); // 0078D563 call 0xc00920
  xmm3=load(&t[24]); // 0078D568 movups xmm3, xmmword ptr [esp + 0x60]
  xmm1=load(&t[8]); // 0078D56D movups xmm1, xmmword ptr [esp + 0x20]
  xmm4=xmm0; // 0078D572 movaps xmm4, xmm0
  xmm6=xmm3; // 0078D575 movaps xmm6, xmm3
  xmm0=xmm1; // 0078D578 movaps xmm0, xmm1
  xmm6=shuffle(xmm6,xmm3,1); // 0078D57B shufps xmm6, xmm3, 1
  xmm0=shuffle(xmm0,xmm1,1); // 0078D57F shufps xmm0, xmm1, 1
  xmm7=xmm4; // 0078D583 movaps xmm7, xmm4
  xmm7=shuffle(xmm7,xmm4,1); // 0078D586 shufps xmm7, xmm4, 1
  xmm1=xmm6; // 0078D58A movaps xmm1, xmm6
  store(&t[20],xmm0); // 0078D58D movups xmmword ptr [esp + 0x50], xmm0
  xmm5=xmm7; // 0078D592 movaps xmm5, xmm7
  xmm1.v[0]=mul(xmm1.v[0],xmm4.v[0]); // 0078D595 mulss xmm1, xmm4
  xmm0=xmm3; // 0078D599 movaps xmm0, xmm3
  xmm5.v[0]=mul(xmm5.v[0],xmm6.v[0]); // 0078D59C mulss xmm5, xmm6
  xmm0=bitXor(xmm0,constant(0xc227b0)); // 0078D5A0 xorps xmm0, xmmword ptr [0xc227b0]
  xmm2=bitXor(xmm2,xmm2); // 0078D5A7 xorps xmm2, xmm2
  xmm1=unpackLow(xmm1,xmm2); // 0078D5AA unpcklps xmm1, xmm2
  xmm2=xmm7; // 0078D5AD movaps xmm2, xmm7
  xmm2.v[0]=mul(xmm2.v[0],t[20]); // 0078D5B0 mulss xmm2, dword ptr [esp + 0x50]
  xmm5=unpackLow(xmm5,xmm0); // 0078D5B6 unpcklps xmm5, xmm0
  xmm0=load(&t[8]); // 0078D5B9 movups xmm0, xmmword ptr [esp + 0x20]
  xmm5=unpackLow(xmm5,xmm1); // 0078D5BE unpcklps xmm5, xmm1
  xmm1=xmm6; // 0078D5C1 movaps xmm1, xmm6
  xmm1.v[0]=mul(xmm1.v[0],xmm0.v[0]); // 0078D5C4 mulss xmm1, xmm0
  store(&t[12],xmm4); // 0078D5C8 movups xmmword ptr [esp + 0x30], xmm4
  xmm4.v[0]=mul(xmm4.v[0],xmm3.v[0]); // 0078D5CD mulss xmm4, xmm3
  store(&t[16],xmm5); // 0078D5D1 movaps xmmword ptr [esp + 0x40], xmm5
  store(&t[32],xmm5); // 0078D5D6 movaps xmmword ptr [esp + 0x80], xmm5
  xmm5=xmm7; // 0078D5DE movaps xmm5, xmm7
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078D5E1 mulss xmm0, xmm4
  xmm5.v[0]=mul(xmm5.v[0],xmm3.v[0]); // 0078D5E5 mulss xmm5, xmm3
  xmm3=bitXor(xmm3,xmm3); // 0078D5E9 xorps xmm3, xmm3
  xmm2.v[0]=add(xmm2.v[0],xmm0.v[0]); // 0078D5EC addss xmm2, xmm0
  xmm0=scalar(t[8]); // 0078D5F0 movss xmm0, dword ptr [esp + 0x20]
  store(&t[24],xmm7); // 0078D5F6 movups xmmword ptr [esp + 0x60], xmm7
  xmm0.v[0]=mul(xmm0.v[0],xmm5.v[0]); // 0078D5FB mulss xmm0, xmm5
  xmm2=unpackLow(xmm2,xmm3); // 0078D5FF unpcklps xmm2, xmm3
  xmm3=load(&t[20]); // 0078D602 movups xmm3, xmmword ptr [esp + 0x50]
  store(&t[4],xmm0); // 0078D607 movaps xmmword ptr [esp + 0x10], xmm0
  xmm0=scalar(t[20]); // 0078D60C movss xmm0, dword ptr [esp + 0x50]
  xmm0.v[0]=mul(xmm0.v[0],t[12]); // 0078D612 mulss xmm0, dword ptr [esp + 0x30]
  xmm7=load(&t[4]); // 0078D618 movaps xmm7, xmmword ptr [esp + 0x10]
  xmm7.v[0]=sub(xmm7.v[0],xmm0.v[0]); // 0078D61D subss xmm7, xmm0
  store(&t[4],xmm7); // 0078D621 movaps xmmword ptr [esp + 0x10], xmm7
  xmm0=load(&t[4]); // 0078D626 movaps xmm0, xmmword ptr [esp + 0x10]
  xmm7=load(&t[24]); // 0078D62B movups xmm7, xmmword ptr [esp + 0x60]
  xmm0=unpackLow(xmm0,xmm1); // 0078D630 unpcklps xmm0, xmm1
  xmm1=xmm3; // 0078D633 movaps xmm1, xmm3
  xmm1.v[0]=mul(xmm1.v[0],xmm4.v[0]); // 0078D636 mulss xmm1, xmm4
  xmm4=load(&t[8]); // 0078D63A movups xmm4, xmmword ptr [esp + 0x20]
  xmm0=unpackLow(xmm0,xmm2); // 0078D63F unpcklps xmm0, xmm2
  xmm2=bitXor(xmm2,xmm2); // 0078D642 xorps xmm2, xmm2
  xmm7.v[0]=mul(xmm7.v[0],xmm4.v[0]); // 0078D645 mulss xmm7, xmm4
  store(&t[4],xmm0); // 0078D649 movaps xmmword ptr [esp + 0x10], xmm0
  store(&t[36],xmm0); // 0078D64E movaps xmmword ptr [esp + 0x90], xmm0
  xmm0=xmm6; // 0078D656 movaps xmm0, xmm6
  xmm6=load(&t[4]); // 0078D659 movaps xmm6, xmmword ptr [esp + 0x10]
  xmm1.v[0]=sub(xmm1.v[0],xmm7.v[0]); // 0078D65E subss xmm1, xmm7
  xmm7=scalar(t[12]); // 0078D662 movss xmm7, dword ptr [esp + 0x30]
  xmm0.v[0]=mul(xmm0.v[0],xmm3.v[0]); // 0078D668 mulss xmm0, xmm3
  xmm7.v[0]=mul(xmm7.v[0],xmm4.v[0]); // 0078D66C mulss xmm7, xmm4
  xmm3.v[0]=mul(xmm3.v[0],xmm5.v[0]); // 0078D670 mulss xmm3, xmm5
  xmm1=unpackLow(xmm1,xmm2); // 0078D674 unpcklps xmm1, xmm2
  xmm7.v[0]=add(xmm7.v[0],xmm3.v[0]); // 0078D677 addss xmm7, xmm3
  xmm7=unpackLow(xmm7,xmm0); // 0078D67B unpcklps xmm7, xmm0
  xmm0=constant(0xc228e0); // 0078D67E movaps xmm0, xmmword ptr [0xc228e0]
  xmm7=unpackLow(xmm7,xmm1); // 0078D685 unpcklps xmm7, xmm1
  break; // 0078D688 jmp 0x78dd4a
 case 1: // Original0078D68D
  xmm0=scalar(e[0]); // 0078D68D movss xmm0, dword ptr [edi]
  xmm1=scalar(e[1]); // 0078D691 movss xmm1, dword ptr [edi + 4]
  xmm0=packedXY(e[0],e[1],backend); // 0078D696 call 0xc00970
  xmm1=xmm0; // 0078D69B movaps xmm1, xmm0
  xmm1=shuffle(xmm1,xmm0,0xe); // 0078D69E shufps xmm1, xmm0, 0xe
  store(&t[20],xmm1); // 0078D6A2 movups xmmword ptr [esp + 0x50], xmm1
  xmm1=scalar(e[2]); // 0078D6A7 movss xmm1, dword ptr [edi + 8]
  store(&t[12],xmm0); // 0078D6AC movups xmmword ptr [esp + 0x30], xmm0
  xmm0=xmm1; // 0078D6B1 movaps xmm0, xmm1
  xmm0=scalarPair(e[2],backend); // 0078D6B4 call 0xc00920
  xmm3=load(&t[20]); // 0078D6B9 movups xmm3, xmmword ptr [esp + 0x50]
  xmm5=load(&t[12]); // 0078D6BE movups xmm5, xmmword ptr [esp + 0x30]
  xmm7=xmm0; // 0078D6C3 movaps xmm7, xmm0
  xmm4=xmm3; // 0078D6C6 movaps xmm4, xmm3
  xmm5=shuffle(xmm5,load(&t[12]),1); // 0078D6C9 shufps xmm5, xmmword ptr [esp + 0x30], 1
  xmm2=bitXor(xmm2,xmm2); // 0078D6CF xorps xmm2, xmm2
  xmm7=shuffle(xmm7,xmm0,1); // 0078D6D2 shufps xmm7, xmm0, 1
  xmm4=shuffle(xmm4,xmm3,1); // 0078D6D6 shufps xmm4, xmm3, 1
  xmm1=xmm7; // 0078D6DA movaps xmm1, xmm7
  store(&t[8],xmm0); // 0078D6DD movups xmmword ptr [esp + 0x20], xmm0
  xmm0=unpackLow(xmm0,xmm2); // 0078D6E2 unpcklps xmm0, xmm2
  store(&t[24],xmm5); // 0078D6E5 movups xmmword ptr [esp + 0x60], xmm5
  xmm5=xmm7; // 0078D6EA movaps xmm5, xmm7
  xmm1.v[0]=mul(xmm1.v[0],xmm3.v[0]); // 0078D6ED mulss xmm1, xmm3
  xmm5.v[0]=mul(xmm5.v[0],xmm4.v[0]); // 0078D6F1 mulss xmm5, xmm4
  xmm1=bitXor(xmm1,constant(0xc227b0)); // 0078D6F5 xorps xmm1, xmmword ptr [0xc227b0]
  store(&t[20],xmm4); // 0078D6FC movups xmmword ptr [esp + 0x50], xmm4
  xmm2=scalar(t[20]); // 0078D701 movss xmm2, dword ptr [esp + 0x50]
  store(&t[16],xmm5); // 0078D707 movaps xmmword ptr [esp + 0x40], xmm5
  xmm4=load(&t[16]); // 0078D70C movaps xmm4, xmmword ptr [esp + 0x40]
  xmm5=load(&t[24]); // 0078D711 movups xmm5, xmmword ptr [esp + 0x60]
  xmm4=unpackLow(xmm4,xmm1); // 0078D716 unpcklps xmm4, xmm1
  xmm1=xmm7; // 0078D719 movaps xmm1, xmm7
  xmm4=unpackLow(xmm4,xmm0); // 0078D71C unpcklps xmm4, xmm0
  xmm0=load(&t[12]); // 0078D71F movups xmm0, xmmword ptr [esp + 0x30]
  store(&t[16],xmm4); // 0078D724 movaps xmmword ptr [esp + 0x40], xmm4
  xmm2.v[0]=mul(xmm2.v[0],xmm0.v[0]); // 0078D729 mulss xmm2, xmm0
  store(&t[32],xmm4); // 0078D72D movaps xmmword ptr [esp + 0x80], xmm4
  xmm4=xmm3; // 0078D735 movaps xmm4, xmm3
  xmm4.v[0]=mul(xmm4.v[0],xmm0.v[0]); // 0078D738 mulss xmm4, xmm0
  xmm0=scalar(t[8]); // 0078D73C movss xmm0, dword ptr [esp + 0x20]
  xmm5.v[0]=mul(xmm5.v[0],xmm3.v[0]); // 0078D742 mulss xmm5, xmm3
  xmm3=bitXor(xmm3,xmm3); // 0078D746 xorps xmm3, xmm3
  store(&t[52],xmm7); // 0078D749 movups xmmword ptr [esp + 0xd0], xmm7
  xmm0.v[0]=mul(xmm0.v[0],xmm5.v[0]); // 0078D751 mulss xmm0, xmm5
  xmm7=xmm4; // 0078D755 movaps xmm7, xmm4
  xmm2.v[0]=add(xmm2.v[0],xmm0.v[0]); // 0078D758 addss xmm2, xmm0
  xmm0=load(&t[24]); // 0078D75C movups xmm0, xmmword ptr [esp + 0x60]
  xmm1.v[0]=mul(xmm1.v[0],xmm0.v[0]); // 0078D761 mulss xmm1, xmm0
  xmm0.v[0]=mul(xmm0.v[0],t[8]); // 0078D765 mulss xmm0, dword ptr [esp + 0x20]
  xmm1=unpackLow(xmm1,xmm3); // 0078D76B unpcklps xmm1, xmm3
  xmm3=load(&t[20]); // 0078D76E movups xmm3, xmmword ptr [esp + 0x50]
  xmm0.v[0]=mul(xmm0.v[0],t[20]); // 0078D773 mulss xmm0, dword ptr [esp + 0x50]
  xmm7.v[0]=sub(xmm7.v[0],xmm0.v[0]); // 0078D779 subss xmm7, xmm0
  store(&t[4],xmm7); // 0078D77D movaps xmmword ptr [esp + 0x10], xmm7
  xmm0=load(&t[4]); // 0078D782 movaps xmm0, xmmword ptr [esp + 0x10]
  xmm7=scalar(t[8]); // 0078D787 movss xmm7, dword ptr [esp + 0x20]
  xmm0=unpackLow(xmm0,xmm2); // 0078D78D unpcklps xmm0, xmm2
  xmm2=bitXor(xmm2,xmm2); // 0078D790 xorps xmm2, xmm2
  xmm0=unpackLow(xmm0,xmm1); // 0078D793 unpcklps xmm0, xmm1
  xmm1=xmm3; // 0078D796 movaps xmm1, xmm3
  xmm1.v[0]=mul(xmm1.v[0],t[24]); // 0078D799 mulss xmm1, dword ptr [esp + 0x60]
  store(&t[4],xmm0); // 0078D79F movaps xmmword ptr [esp + 0x10], xmm0
  store(&t[36],xmm0); // 0078D7A4 movaps xmmword ptr [esp + 0x90], xmm0
  xmm0=scalar(t[8]); // 0078D7AC movss xmm0, dword ptr [esp + 0x20]
  xmm6=load(&t[4]); // 0078D7B2 movaps xmm6, xmmword ptr [esp + 0x10]
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078D7B7 mulss xmm0, xmm4
  xmm4=load(&t[12]); // 0078D7BB movups xmm4, xmmword ptr [esp + 0x30]
  xmm1.v[0]=sub(xmm1.v[0],xmm0.v[0]); // 0078D7C0 subss xmm1, xmm0
  xmm0=load(&t[52]); // 0078D7C4 movups xmm0, xmmword ptr [esp + 0xd0]
  xmm7.v[0]=mul(xmm7.v[0],xmm4.v[0]); // 0078D7CC mulss xmm7, xmm4
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078D7D0 mulss xmm0, xmm4
  xmm7.v[0]=mul(xmm7.v[0],xmm3.v[0]); // 0078D7D4 mulss xmm7, xmm3
  xmm0=bitXor(xmm0,constant(0xc227b0)); // 0078D7D8 xorps xmm0, xmmword ptr [0xc227b0]
  xmm0=unpackLow(xmm0,xmm2); // 0078D7DF unpcklps xmm0, xmm2
  xmm7.v[0]=add(xmm7.v[0],xmm5.v[0]); // 0078D7E2 addss xmm7, xmm5
  xmm7=unpackLow(xmm7,xmm1); // 0078D7E6 unpcklps xmm7, xmm1
  xmm7=unpackLow(xmm7,xmm0); // 0078D7E9 unpcklps xmm7, xmm0
  xmm0=constant(0xc228e0); // 0078D7EC movaps xmm0, xmmword ptr [0xc228e0]
  break; // 0078D7F3 jmp 0x78dd4a
 case 2: // Original0078D7F8
  xmm0=scalar(e[0]); // 0078D7F8 movss xmm0, dword ptr [edi]
  xmm1=scalar(e[1]); // 0078D7FC movss xmm1, dword ptr [edi + 4]
  xmm0=packedXY(e[0],e[1],backend); // 0078D801 call 0xc00970
  xmm1=xmm0; // 0078D806 movaps xmm1, xmm0
  xmm1=shuffle(xmm1,xmm0,0xe); // 0078D809 shufps xmm1, xmm0, 0xe
  store(&t[12],xmm0); // 0078D80D movups xmmword ptr [esp + 0x30], xmm0
  xmm0=scalar(e[2]); // 0078D812 movss xmm0, dword ptr [edi + 8]
  store(&t[20],xmm1); // 0078D817 movups xmmword ptr [esp + 0x50], xmm1
  xmm0=scalarPair(e[2],backend); // 0078D81C call 0xc00920
  xmm5=load(&t[20]); // 0078D821 movups xmm5, xmmword ptr [esp + 0x50]
  xmm2=load(&t[12]); // 0078D826 movups xmm2, xmmword ptr [esp + 0x30]
  xmm1=xmm0; // 0078D82B movaps xmm1, xmm0
  xmm3=xmm5; // 0078D82E movaps xmm3, xmm5
  xmm3.v[0]=mul(xmm3.v[0],xmm2.v[0]); // 0078D831 mulss xmm3, xmm2
  xmm0=xmm2; // 0078D835 movaps xmm0, xmm2
  xmm0=shuffle(xmm0,xmm2,1); // 0078D838 shufps xmm0, xmm2, 1
  xmm7=xmm1; // 0078D83C movaps xmm7, xmm1
  xmm7=shuffle(xmm7,xmm1,1); // 0078D83F shufps xmm7, xmm1, 1
  xmm2=xmm0; // 0078D843 movaps xmm2, xmm0
  store(&t[8],xmm1); // 0078D846 movups xmmword ptr [esp + 0x20], xmm1
  store(&t[24],xmm0); // 0078D84B movups xmmword ptr [esp + 0x60], xmm0
  xmm6=xmm5; // 0078D850 movaps xmm6, xmm5
  xmm2.v[0]=mul(xmm2.v[0],xmm5.v[0]); // 0078D853 mulss xmm2, xmm5
  xmm6=shuffle(xmm6,xmm5,1); // 0078D857 shufps xmm6, xmm5, 1
  xmm0=xmm7; // 0078D85B movaps xmm0, xmm7
  xmm0.v[0]=mul(xmm0.v[0],xmm3.v[0]); // 0078D85E mulss xmm0, xmm3
  xmm1=xmm6; // 0078D862 movaps xmm1, xmm6
  xmm1.v[0]=mul(xmm1.v[0],t[8]); // 0078D865 mulss xmm1, dword ptr [esp + 0x20]
  xmm4=bitXor(xmm4,xmm4); // 0078D86B xorps xmm4, xmm4
  xmm2=bitXor(xmm2,constant(0xc227b0)); // 0078D86E xorps xmm2, xmmword ptr [0xc227b0]
  xmm5=load(&t[8]); // 0078D875 movups xmm5, xmmword ptr [esp + 0x20]
  xmm1.v[0]=add(xmm1.v[0],xmm0.v[0]); // 0078D87A addss xmm1, xmm0
  xmm0=xmm7; // 0078D87E movaps xmm0, xmm7
  xmm0.v[0]=mul(xmm0.v[0],xmm6.v[0]); // 0078D881 mulss xmm0, xmm6
  store(&t[16],xmm0); // 0078D885 movaps xmmword ptr [esp + 0x40], xmm0
  xmm0=scalar(t[8]); // 0078D88A movss xmm0, dword ptr [esp + 0x20]
  xmm0.v[0]=mul(xmm0.v[0],xmm3.v[0]); // 0078D890 mulss xmm0, xmm3
  xmm3=load(&t[16]); // 0078D894 movaps xmm3, xmmword ptr [esp + 0x40]
  xmm1=unpackLow(xmm1,xmm4); // 0078D899 unpcklps xmm1, xmm4
  xmm4=xmm6; // 0078D89C movaps xmm4, xmm6
  xmm3.v[0]=sub(xmm3.v[0],xmm0.v[0]); // 0078D89F subss xmm3, xmm0
  xmm0=scalar(t[12]); // 0078D8A3 movss xmm0, dword ptr [esp + 0x30]
  xmm4.v[0]=mul(xmm4.v[0],xmm0.v[0]); // 0078D8A9 mulss xmm4, xmm0
  xmm3=unpackLow(xmm3,xmm2); // 0078D8AD unpcklps xmm3, xmm2
  xmm2=bitXor(xmm2,xmm2); // 0078D8B0 xorps xmm2, xmm2
  xmm3=unpackLow(xmm3,xmm1); // 0078D8B3 unpcklps xmm3, xmm1
  xmm1=xmm7; // 0078D8B6 movaps xmm1, xmm7
  store(&t[16],xmm3); // 0078D8B9 movaps xmmword ptr [esp + 0x40], xmm3
  store(&t[32],xmm3); // 0078D8BE movaps xmmword ptr [esp + 0x80], xmm3
  xmm3=load(&t[24]); // 0078D8C6 movups xmm3, xmmword ptr [esp + 0x60]
  xmm1.v[0]=mul(xmm1.v[0],xmm3.v[0]); // 0078D8CB mulss xmm1, xmm3
  xmm3.v[0]=mul(xmm3.v[0],t[8]); // 0078D8CF mulss xmm3, dword ptr [esp + 0x20]
  xmm1=unpackLow(xmm1,xmm2); // 0078D8D5 unpcklps xmm1, xmm2
  xmm2=xmm5; // 0078D8D8 movaps xmm2, xmm5
  xmm3=bitXor(xmm3,constant(0xc227b0)); // 0078D8DB xorps xmm3, xmmword ptr [0xc227b0]
  xmm3=unpackLow(xmm3,xmm0); // 0078D8E2 unpcklps xmm3, xmm0
  xmm0=xmm7; // 0078D8E5 movaps xmm0, xmm7
  xmm3=unpackLow(xmm3,xmm1); // 0078D8E8 unpcklps xmm3, xmm1
  xmm1=xmm6; // 0078D8EB movaps xmm1, xmm6
  xmm6=load(&t[20]); // 0078D8EE movups xmm6, xmmword ptr [esp + 0x50]
  xmm1.v[0]=mul(xmm1.v[0],t[24]); // 0078D8F3 mulss xmm1, dword ptr [esp + 0x60]
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078D8F9 mulss xmm0, xmm4
  xmm7.v[0]=mul(xmm7.v[0],xmm6.v[0]); // 0078D8FD mulss xmm7, xmm6
  xmm2.v[0]=mul(xmm2.v[0],xmm6.v[0]); // 0078D901 mulss xmm2, xmm6
  xmm4.v[0]=mul(xmm4.v[0],xmm5.v[0]); // 0078D905 mulss xmm4, xmm5
  xmm2.v[0]=sub(xmm2.v[0],xmm0.v[0]); // 0078D909 subss xmm2, xmm0
  store(&t[4],xmm3); // 0078D90D movaps xmmword ptr [esp + 0x10], xmm3
  xmm0=constant(0xc228e0); // 0078D912 movaps xmm0, xmmword ptr [0xc228e0]
  xmm6=load(&t[4]); // 0078D919 movaps xmm6, xmmword ptr [esp + 0x10]
  xmm7.v[0]=add(xmm7.v[0],xmm4.v[0]); // 0078D91E addss xmm7, xmm4
  store(&t[36],xmm3); // 0078D922 movaps xmmword ptr [esp + 0x90], xmm3
  xmm3=bitXor(xmm3,xmm3); // 0078D92A xorps xmm3, xmm3
  xmm2=unpackLow(xmm2,xmm3); // 0078D92D unpcklps xmm2, xmm3
  xmm7=unpackLow(xmm7,xmm1); // 0078D930 unpcklps xmm7, xmm1
  xmm7=unpackLow(xmm7,xmm2); // 0078D933 unpcklps xmm7, xmm2
  break; // 0078D936 jmp 0x78dd4a
 case 3: // Original0078D93B
  xmm0=scalar(e[0]); // 0078D93B movss xmm0, dword ptr [edi]
  xmm1=scalar(e[1]); // 0078D93F movss xmm1, dword ptr [edi + 4]
  xmm0=packedXY(e[0],e[1],backend); // 0078D944 call 0xc00970
  xmm1=xmm0; // 0078D949 movaps xmm1, xmm0
  xmm1=shuffle(xmm1,xmm0,0xe); // 0078D94C shufps xmm1, xmm0, 0xe
  store(&t[8],xmm0); // 0078D950 movups xmmword ptr [esp + 0x20], xmm0
  xmm0=scalar(e[2]); // 0078D955 movss xmm0, dword ptr [edi + 8]
  store(&t[12],xmm1); // 0078D95A movups xmmword ptr [esp + 0x30], xmm1
  xmm0=scalarPair(e[2],backend); // 0078D95F call 0xc00920
  xmm3=load(&t[12]); // 0078D964 movups xmm3, xmmword ptr [esp + 0x30]
  xmm2=load(&t[8]); // 0078D969 movups xmm2, xmmword ptr [esp + 0x20]
  xmm1=xmm0; // 0078D96E movaps xmm1, xmm0
  xmm0=xmm3; // 0078D971 movaps xmm0, xmm3
  xmm0=shuffle(xmm0,xmm3,1); // 0078D974 shufps xmm0, xmm3, 1
  xmm7=xmm1; // 0078D978 movaps xmm7, xmm1
  xmm7=shuffle(xmm7,xmm1,1); // 0078D97B shufps xmm7, xmm1, 1
  xmm5=xmm0; // 0078D97F movaps xmm5, xmm0
  store(&t[24],xmm1); // 0078D982 movups xmmword ptr [esp + 0x60], xmm1
  xmm1=xmm0; // 0078D987 movaps xmm1, xmm0
  xmm3.v[0]=mul(xmm3.v[0],xmm2.v[0]); // 0078D98A mulss xmm3, xmm2
  store(&t[20],xmm0); // 0078D98E movups xmmword ptr [esp + 0x50], xmm0
  xmm0=load(&t[24]); // 0078D993 movups xmm0, xmmword ptr [esp + 0x60]
  xmm6=xmm2; // 0078D998 movaps xmm6, xmm2
  xmm1.v[0]=mul(xmm1.v[0],xmm0.v[0]); // 0078D99B mulss xmm1, xmm0
  xmm6=shuffle(xmm6,xmm2,1); // 0078D99F shufps xmm6, xmm2, 1
  xmm2=bitXor(xmm2,xmm2); // 0078D9A3 xorps xmm2, xmm2
  xmm5.v[0]=mul(xmm5.v[0],xmm6.v[0]); // 0078D9A6 mulss xmm5, xmm6
  xmm4=xmm6; // 0078D9AA movaps xmm4, xmm6
  xmm1.v[0]=mul(xmm1.v[0],t[8]); // 0078D9AD mulss xmm1, dword ptr [esp + 0x20]
  xmm4.v[0]=mul(xmm4.v[0],t[12]); // 0078D9B3 mulss xmm4, dword ptr [esp + 0x30]
  xmm0.v[0]=mul(xmm0.v[0],xmm5.v[0]); // 0078D9B9 mulss xmm0, xmm5
  xmm1.v[0]=sub(xmm1.v[0],xmm4.v[0]); // 0078D9BD subss xmm1, xmm4
  store(&t[52],xmm6); // 0078D9C1 movups xmmword ptr [esp + 0xd0], xmm6
  xmm6=xmm7; // 0078D9C9 movaps xmm6, xmm7
  xmm0.v[0]=add(xmm0.v[0],xmm3.v[0]); // 0078D9CC addss xmm0, xmm3
  xmm6.v[0]=mul(xmm6.v[0],t[20]); // 0078D9D0 mulss xmm6, dword ptr [esp + 0x50]
  store(&t[48],xmm7); // 0078D9D6 movups xmmword ptr [esp + 0xc0], xmm7
  xmm6=unpackLow(xmm6,xmm1); // 0078D9DE unpcklps xmm6, xmm1
  xmm0=unpackLow(xmm0,xmm2); // 0078D9E1 unpcklps xmm0, xmm2
  store(&t[16],xmm6); // 0078D9E4 movaps xmmword ptr [esp + 0x40], xmm6
  xmm1=load(&t[16]); // 0078D9E9 movaps xmm1, xmmword ptr [esp + 0x40]
  xmm6=load(&t[52]); // 0078D9EE movups xmm6, xmmword ptr [esp + 0xd0]
  xmm1=unpackLow(xmm1,xmm0); // 0078D9F6 unpcklps xmm1, xmm0
  xmm0=xmm7; // 0078D9F9 movaps xmm0, xmm7
  xmm0.v[0]=mul(xmm0.v[0],t[8]); // 0078D9FC mulss xmm0, dword ptr [esp + 0x20]
  store(&t[16],xmm1); // 0078DA02 movaps xmmword ptr [esp + 0x40], xmm1
  store(&t[32],xmm1); // 0078DA07 movaps xmmword ptr [esp + 0x80], xmm1
  xmm1=xmm7; // 0078DA0F movaps xmm1, xmm7
  xmm1.v[0]=mul(xmm1.v[0],xmm6.v[0]); // 0078DA12 mulss xmm1, xmm6
  xmm6=load(&t[24]); // 0078DA16 movups xmm6, xmmword ptr [esp + 0x60]
  xmm1=unpackLow(xmm1,xmm2); // 0078DA1B unpcklps xmm1, xmm2
  xmm7=xmm6; // 0078DA1E movaps xmm7, xmm6
  xmm7=bitXor(xmm7,constant(0xc227b0)); // 0078DA21 xorps xmm7, xmmword ptr [0xc227b0]
  xmm7=unpackLow(xmm7,xmm0); // 0078DA28 unpcklps xmm7, xmm0
  store(&t[4],xmm7); // 0078DA2B movaps xmmword ptr [esp + 0x10], xmm7
  xmm0=load(&t[4]); // 0078DA30 movaps xmm0, xmmword ptr [esp + 0x10]
  xmm7=load(&t[48]); // 0078DA35 movups xmm7, xmmword ptr [esp + 0xc0]
  xmm0=unpackLow(xmm0,xmm1); // 0078DA3D unpcklps xmm0, xmm1
  xmm1=xmm6; // 0078DA40 movaps xmm1, xmm6
  xmm7.v[0]=mul(xmm7.v[0],t[12]); // 0078DA43 mulss xmm7, dword ptr [esp + 0x30]
  store(&t[4],xmm0); // 0078DA49 movaps xmmword ptr [esp + 0x10], xmm0
  xmm1.v[0]=mul(xmm1.v[0],xmm3.v[0]); // 0078DA4E mulss xmm1, xmm3
  xmm3=load(&t[20]); // 0078DA52 movups xmm3, xmmword ptr [esp + 0x50]
  store(&t[36],xmm0); // 0078DA57 movaps xmmword ptr [esp + 0x90], xmm0
  xmm0=xmm6; // 0078DA5F movaps xmm0, xmm6
  xmm3.v[0]=mul(xmm3.v[0],t[8]); // 0078DA62 mulss xmm3, dword ptr [esp + 0x20]
  xmm1.v[0]=add(xmm1.v[0],xmm5.v[0]); // 0078DA68 addss xmm1, xmm5
  xmm6=load(&t[4]); // 0078DA6C movaps xmm6, xmmword ptr [esp + 0x10]
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078DA71 mulss xmm0, xmm4
  xmm7=unpackLow(xmm7,xmm1); // 0078DA75 unpcklps xmm7, xmm1
  xmm0.v[0]=sub(xmm0.v[0],xmm3.v[0]); // 0078DA78 subss xmm0, xmm3
  xmm0=unpackLow(xmm0,xmm2); // 0078DA7C unpcklps xmm0, xmm2
  xmm7=unpackLow(xmm7,xmm0); // 0078DA7F unpcklps xmm7, xmm0
  xmm0=constant(0xc228e0); // 0078DA82 movaps xmm0, xmmword ptr [0xc228e0]
  break; // 0078DA89 jmp 0x78dd4a
 case 4: // Original0078DA8E
  xmm2=scalar(e[1]); // 0078DA8E movss xmm2, dword ptr [edi + 4]
  xmm0=scalar(e[0]); // 0078DA93 movss xmm0, dword ptr [edi]
  xmm1=xmm2; // 0078DA97 movaps xmm1, xmm2
  xmm0=packedXY(e[0],e[1],backend); // 0078DA9A call 0xc00970
  xmm1=xmm0; // 0078DA9F movaps xmm1, xmm0
  xmm1=shuffle(xmm1,xmm0,0xe); // 0078DAA2 shufps xmm1, xmm0, 0xe
  store(&t[4],xmm0); // 0078DAA6 movups xmmword ptr [esp + 0x10], xmm0
  xmm0=scalar(e[2]); // 0078DAAB movss xmm0, dword ptr [edi + 8]
  store(&t[8],xmm1); // 0078DAB0 movups xmmword ptr [esp + 0x20], xmm1
  xmm0=scalarPair(e[2],backend); // 0078DAB5 call 0xc00920
  xmm1=load(&t[8]); // 0078DABA movups xmm1, xmmword ptr [esp + 0x20]
  xmm5=xmm0; // 0078DABF movaps xmm5, xmm0
  xmm3=bitXor(xmm3,xmm3); // 0078DAC2 xorps xmm3, xmm3
  xmm0=load(&t[4]); // 0078DAC5 movups xmm0, xmmword ptr [esp + 0x10]
  xmm6=xmm1; // 0078DACA movaps xmm6, xmm1
  xmm2=xmm5; // 0078DACD movaps xmm2, xmm5
  xmm2.v[0]=mul(xmm2.v[0],xmm0.v[0]); // 0078DAD0 mulss xmm2, xmm0
  xmm7=xmm0; // 0078DAD4 movaps xmm7, xmm0
  xmm7=shuffle(xmm7,xmm0,1); // 0078DAD7 shufps xmm7, xmm0, 1
  xmm4=xmm5; // 0078DADB movaps xmm4, xmm5
  xmm6=shuffle(xmm6,xmm1,1); // 0078DADE shufps xmm6, xmm1, 1
  xmm4=shuffle(xmm4,xmm5,1); // 0078DAE2 shufps xmm4, xmm5, 1
  xmm2.v[0]=mul(xmm2.v[0],xmm6.v[0]); // 0078DAE6 mulss xmm2, xmm6
  xmm0=xmm4; // 0078DAEA movaps xmm0, xmm4
  xmm0.v[0]=mul(xmm0.v[0],xmm1.v[0]); // 0078DAED mulss xmm0, xmm1
  xmm1=xmm7; // 0078DAF1 movaps xmm1, xmm7
  store(&t[48],xmm7); // 0078DAF4 movups xmmword ptr [esp + 0xc0], xmm7
  xmm2.v[0]=sub(xmm2.v[0],xmm0.v[0]); // 0078DAFC subss xmm2, xmm0
  xmm1.v[0]=mul(xmm1.v[0],xmm5.v[0]); // 0078DB00 mulss xmm1, xmm5
  xmm0=scalar(t[8]); // 0078DB04 movss xmm0, dword ptr [esp + 0x20]
  xmm0.v[0]=mul(xmm0.v[0],t[4]); // 0078DB0A mulss xmm0, dword ptr [esp + 0x10]
  xmm1=unpackLow(xmm1,xmm3); // 0078DB10 unpcklps xmm1, xmm3
  xmm0.v[0]=mul(xmm0.v[0],xmm5.v[0]); // 0078DB13 mulss xmm0, xmm5
  store(&t[16],xmm0); // 0078DB17 movaps xmmword ptr [esp + 0x40], xmm0
  xmm0=xmm4; // 0078DB1C movaps xmm0, xmm4
  xmm7=load(&t[16]); // 0078DB1F movaps xmm7, xmmword ptr [esp + 0x40]
  xmm0.v[0]=mul(xmm0.v[0],xmm6.v[0]); // 0078DB24 mulss xmm0, xmm6
  xmm7.v[0]=add(xmm7.v[0],xmm0.v[0]); // 0078DB28 addss xmm7, xmm0
  store(&t[16],xmm7); // 0078DB2C movaps xmmword ptr [esp + 0x40], xmm7
  xmm0=load(&t[16]); // 0078DB31 movaps xmm0, xmmword ptr [esp + 0x40]
  xmm0=unpackLow(xmm0,xmm2); // 0078DB36 unpcklps xmm0, xmm2
  xmm2=xmm6; // 0078DB39 movaps xmm2, xmm6
  xmm2.v[0]=mul(xmm2.v[0],t[4]); // 0078DB3C mulss xmm2, dword ptr [esp + 0x10]
  xmm0=unpackLow(xmm0,xmm1); // 0078DB42 unpcklps xmm0, xmm1
  xmm1=xmm4; // 0078DB45 movaps xmm1, xmm4
  store(&t[16],xmm0); // 0078DB48 movaps xmmword ptr [esp + 0x40], xmm0
  store(&t[32],xmm0); // 0078DB4D movaps xmmword ptr [esp + 0x80], xmm0
  xmm0=xmm5; // 0078DB55 movaps xmm0, xmm5
  xmm0.v[0]=mul(xmm0.v[0],t[8]); // 0078DB58 mulss xmm0, dword ptr [esp + 0x20]
  xmm7=load(&t[48]); // 0078DB5E movups xmm7, xmmword ptr [esp + 0xc0]
  xmm2.v[0]=mul(xmm2.v[0],xmm4.v[0]); // 0078DB66 mulss xmm2, xmm4
  xmm1.v[0]=mul(xmm1.v[0],xmm7.v[0]); // 0078DB6A mulss xmm1, xmm7
  xmm2.v[0]=add(xmm2.v[0],xmm0.v[0]); // 0078DB6E addss xmm2, xmm0
  xmm0=xmm4; // 0078DB72 movaps xmm0, xmm4
  xmm4=load(&t[4]); // 0078DB75 movups xmm4, xmmword ptr [esp + 0x10]
  xmm1=unpackLow(xmm1,xmm3); // 0078DB7A unpcklps xmm1, xmm3
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078DB7D mulss xmm0, xmm4
  xmm0.v[0]=mul(xmm0.v[0],t[8]); // 0078DB81 mulss xmm0, dword ptr [esp + 0x20]
  store(&t[4],xmm0); // 0078DB87 movaps xmmword ptr [esp + 0x10], xmm0
  xmm0=xmm6; // 0078DB8C movaps xmm0, xmm6
  xmm0.v[0]=mul(xmm0.v[0],xmm5.v[0]); // 0078DB8F mulss xmm0, xmm5
  xmm5=load(&t[4]); // 0078DB93 movaps xmm5, xmmword ptr [esp + 0x10]
  xmm5.v[0]=sub(xmm5.v[0],xmm0.v[0]); // 0078DB98 subss xmm5, xmm0
  xmm0=xmm6; // 0078DB9C movaps xmm0, xmm6
  xmm0.v[0]=mul(xmm0.v[0],xmm7.v[0]); // 0078DB9F mulss xmm0, xmm7
  xmm7.v[0]=mul(xmm7.v[0],t[8]); // 0078DBA3 mulss xmm7, dword ptr [esp + 0x20]
  xmm5=unpackLow(xmm5,xmm2); // 0078DBA9 unpcklps xmm5, xmm2
  xmm2=bitXor(xmm2,xmm2); // 0078DBAC xorps xmm2, xmm2
  xmm5=unpackLow(xmm5,xmm1); // 0078DBAF unpcklps xmm5, xmm1
  xmm1=xmm4; // 0078DBB2 movaps xmm1, xmm4
  xmm1=bitXor(xmm1,constant(0xc227b0)); // 0078DBB5 xorps xmm1, xmmword ptr [0xc227b0]
  xmm7=unpackLow(xmm7,xmm0); // 0078DBBC unpcklps xmm7, xmm0
  xmm0=constant(0xc228e0); // 0078DBBF movaps xmm0, xmmword ptr [0xc228e0]
  xmm1=unpackLow(xmm1,xmm2); // 0078DBC6 unpcklps xmm1, xmm2
  store(&t[4],xmm5); // 0078DBC9 movaps xmmword ptr [esp + 0x10], xmm5
  xmm6=load(&t[4]); // 0078DBCE movaps xmm6, xmmword ptr [esp + 0x10]
  store(&t[36],xmm5); // 0078DBD3 movaps xmmword ptr [esp + 0x90], xmm5
  xmm7=unpackLow(xmm7,xmm1); // 0078DBDB unpcklps xmm7, xmm1
  break; // 0078DBDE jmp 0x78dd4a
 case 5: // Original0078DBE3
  xmm0=scalar(e[0]); // 0078DBE3 movss xmm0, dword ptr [edi]
  xmm1=scalar(e[1]); // 0078DBE7 movss xmm1, dword ptr [edi + 4]
  xmm0=packedXY(e[0],e[1],backend); // 0078DBEC call 0xc00970
  xmm1=xmm0; // 0078DBF1 movaps xmm1, xmm0
  xmm1=shuffle(xmm1,xmm0,0xe); // 0078DBF4 shufps xmm1, xmm0, 0xe
  store(&t[4],xmm0); // 0078DBF8 movups xmmword ptr [esp + 0x10], xmm0
  xmm0=scalar(e[2]); // 0078DBFD movss xmm0, dword ptr [edi + 8]
  store(&t[8],xmm1); // 0078DC02 movups xmmword ptr [esp + 0x20], xmm1
  xmm0=scalarPair(e[2],backend); // 0078DC07 call 0xc00920
  xmm1=load(&t[4]); // 0078DC0C movups xmm1, xmmword ptr [esp + 0x10]
  xmm2=load(&t[8]); // 0078DC11 movups xmm2, xmmword ptr [esp + 0x20]
  xmm7=xmm0; // 0078DC16 movaps xmm7, xmm0
  xmm3=bitXor(xmm3,xmm3); // 0078DC19 xorps xmm3, xmm3
  xmm0=xmm1; // 0078DC1C movaps xmm0, xmm1
  xmm5=xmm7; // 0078DC1F movaps xmm5, xmm7
  xmm0=shuffle(xmm0,xmm1,1); // 0078DC22 shufps xmm0, xmm1, 1
  xmm4=xmm2; // 0078DC26 movaps xmm4, xmm2
  store(&t[12],xmm0); // 0078DC29 movups xmmword ptr [esp + 0x30], xmm0
  xmm5=shuffle(xmm5,xmm7,1); // 0078DC2E shufps xmm5, xmm7, 1
  xmm4=shuffle(xmm4,xmm2,1); // 0078DC32 shufps xmm4, xmm2, 1
  xmm6=xmm5; // 0078DC36 movaps xmm6, xmm5
  xmm6.v[0]=mul(xmm6.v[0],xmm0.v[0]); // 0078DC39 mulss xmm6, xmm0
  xmm2=xmm7; // 0078DC3D movaps xmm2, xmm7
  xmm0=scalar(t[8]); // 0078DC40 movss xmm0, dword ptr [esp + 0x20]
  xmm2.v[0]=mul(xmm2.v[0],xmm1.v[0]); // 0078DC46 mulss xmm2, xmm1
  xmm1=xmm5; // 0078DC4A movaps xmm1, xmm5
  xmm1.v[0]=mul(xmm1.v[0],t[8]); // 0078DC4D mulss xmm1, dword ptr [esp + 0x20]
  xmm0.v[0]=mul(xmm0.v[0],xmm6.v[0]); // 0078DC53 mulss xmm0, xmm6
  xmm1.v[0]=mul(xmm1.v[0],t[4]); // 0078DC57 mulss xmm1, dword ptr [esp + 0x10]
  xmm2.v[0]=sub(xmm2.v[0],xmm0.v[0]); // 0078DC5D subss xmm2, xmm0
  xmm0=scalar(t[12]); // 0078DC61 movss xmm0, dword ptr [esp + 0x30]
  xmm0.v[0]=mul(xmm0.v[0],xmm7.v[0]); // 0078DC67 mulss xmm0, xmm7
  store(&t[48],xmm4); // 0078DC6B movups xmmword ptr [esp + 0xc0], xmm4
  xmm1.v[0]=add(xmm1.v[0],xmm0.v[0]); // 0078DC73 addss xmm1, xmm0
  xmm0=xmm5; // 0078DC77 movaps xmm0, xmm5
  xmm0.v[0]=mul(xmm0.v[0],xmm4.v[0]); // 0078DC7A mulss xmm0, xmm4
  xmm4=bitXor(xmm4,xmm4); // 0078DC7E xorps xmm4, xmm4
  xmm0=unpackLow(xmm0,xmm2); // 0078DC81 unpcklps xmm0, xmm2
  xmm2=scalar(t[12]); // 0078DC84 movss xmm2, dword ptr [esp + 0x30]
  xmm1=unpackLow(xmm1,xmm3); // 0078DC8A unpcklps xmm1, xmm3
  xmm0=unpackLow(xmm0,xmm1); // 0078DC8D unpcklps xmm0, xmm1
  xmm1=load(&t[4]); // 0078DC90 movups xmm1, xmmword ptr [esp + 0x10]
  store(&t[16],xmm0); // 0078DC95 movaps xmmword ptr [esp + 0x40], xmm0
  store(&t[32],xmm0); // 0078DC9A movaps xmmword ptr [esp + 0x80], xmm0
  xmm0=load(&t[8]); // 0078DCA2 movups xmm0, xmmword ptr [esp + 0x20]
  xmm5.v[0]=mul(xmm5.v[0],xmm1.v[0]); // 0078DCA7 mulss xmm5, xmm1
  xmm2.v[0]=mul(xmm2.v[0],xmm0.v[0]); // 0078DCAB mulss xmm2, xmm0
  xmm0.v[0]=mul(xmm0.v[0],xmm1.v[0]); // 0078DCAF mulss xmm0, xmm1
  xmm1=xmm6; // 0078DCB3 movaps xmm1, xmm6
  xmm2.v[0]=mul(xmm2.v[0],xmm7.v[0]); // 0078DCB6 mulss xmm2, xmm7
  xmm0.v[0]=mul(xmm0.v[0],xmm7.v[0]); // 0078DCBA mulss xmm0, xmm7
  xmm2.v[0]=add(xmm2.v[0],xmm5.v[0]); // 0078DCBE addss xmm2, xmm5
  xmm5=load(&t[48]); // 0078DCC2 movups xmm5, xmmword ptr [esp + 0xc0]
  xmm1.v[0]=sub(xmm1.v[0],xmm0.v[0]); // 0078DCCA subss xmm1, xmm0
  xmm6=xmm5; // 0078DCCE movaps xmm6, xmm5
  xmm0=xmm5; // 0078DCD1 movaps xmm0, xmm5
  xmm0.v[0]=mul(xmm0.v[0],t[12]); // 0078DCD4 mulss xmm0, dword ptr [esp + 0x30]
  xmm6.v[0]=mul(xmm6.v[0],xmm7.v[0]); // 0078DCDA mulss xmm6, xmm7
  xmm7=scalar(t[8]); // 0078DCDE movss xmm7, dword ptr [esp + 0x20]
  xmm1=unpackLow(xmm1,xmm4); // 0078DCE4 unpcklps xmm1, xmm4
  xmm6=bitXor(xmm6,constant(0xc227b0)); // 0078DCE7 xorps xmm6, xmmword ptr [0xc227b0]
  xmm6=unpackLow(xmm6,xmm2); // 0078DCEE unpcklps xmm6, xmm2
  xmm2=bitXor(xmm2,xmm2); // 0078DCF1 xorps xmm2, xmm2
  xmm6=unpackLow(xmm6,xmm1); // 0078DCF4 unpcklps xmm6, xmm1
  xmm1=xmm5; // 0078DCF7 movaps xmm1, xmm5
  xmm1.v[0]=mul(xmm1.v[0],t[4]); // 0078DCFA mulss xmm1, dword ptr [esp + 0x10]
  xmm7=unpackLow(xmm7,xmm0); // 0078DD00 unpcklps xmm7, xmm0
  xmm0=constant(0xc228e0); // 0078DD03 movaps xmm0, xmmword ptr [0xc228e0]
  xmm1=bitXor(xmm1,constant(0xc227b0)); // 0078DD0A xorps xmm1, xmmword ptr [0xc227b0]
  xmm1=unpackLow(xmm1,xmm2); // 0078DD11 unpcklps xmm1, xmm2
  xmm7=unpackLow(xmm7,xmm1); // 0078DD14 unpcklps xmm7, xmm1
  break; // 0078DD17 jmp 0x78dd42
