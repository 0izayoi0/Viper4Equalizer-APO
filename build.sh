D=../ViPERDSP; mkdir -p obj
F="-O2 -D_USE_MATH_DEFINES -I$D -I$D/include"
for s in $(grep -oE 'viper/[A-Za-z0-9_/]+\.(cpp|c)\b' $D/CMakeLists.txt); do o=obj/$(basename ${s%.*}).o
 if [[ $s == *.c ]]; then x86_64-w64-mingw32-gcc $F -c $D/$s -o $o; else x86_64-w64-mingw32-g++ -std=c++17 -include stdlib.h -include math.h -include cstdint -include cstddef -include cstring -include cmath -include algorithm $F -c $D/$s -o $o; fi || { echo FAIL $s; exit 1; }
done
x86_64-w64-mingw32-g++ -std=c++17 -include stdlib.h -include math.h -include cstdint -include cstddef $F -O1 -shared -static -s full.cpp obj/*.o -o ViPERFull.dll -lcomctl32 -luser32 -lgdi32 -luxtheme -lcomdlg32 -lcomdlg32 || exit 1
