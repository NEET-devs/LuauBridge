#!/bin/bash
LUAU_VERSION="0.749"
baseDir="$PWD"
buildDir="$baseDir/build/$PLATFORM-$ARCH"
JAVA_HOME=$baseDir/jdks/"$PLATFORM"_"$ARCH"
compileTimeArgs="-fPIC "
specialLinkArgs=""

if [ "$PLATFORM" == win32 ]; then 
  OUTPUTNAME=luaubridged.dll
  #https://sourceforge.net/p/mingw-w64/mailman/message/59122095/
  #https://github.com/brechtsanders/winlibs_mingw/issues/232#issuecomment-2265205348
  compileTimeArgs+="-pthread"
  specialLinkArgs="-static-libgcc -static-libstdc++ -static -lwinpthread "
else
  if [ "$PLATFORM" == darwin ]; then 
    OUTPUTNAME=luabridged.dylib
  else
    OUTPUTNAME=luaubridged.so
  fi
fi

if [ "$MAKE_LUAU" == true ]; then
  if ! [ -d "build" ]; then
    mkdir build
  fi
  cd build

  if [ -d "$baseDir/build/luau" ]; then
    cd luau
    git fetch
  else
    git clone https://github.com/luau-lang/luau luau
	cd luau
  fi
  git checkout $LUAU_VERSION
  cd ..

  rm -rf $buildDir
  mkdir $buildDir && cd $buildDir

  mkdir cmake && cd cmake 
  cmake "$baseDir/build/luau" -DCMAKE_CXX_FLAGS="$compileTimeArgs" -DCMAKE_BUILD_TYPE=Release #-DLUAU_BUILD_SHARED=ON
  cmake --build . --target Luau.VM --config Release
  cmake --build . --target Luau.Compiler --config Release
  
  mv *.a ..
  
  cd ..
fi

"$CXX" -c $baseDir/LuaBridge.cpp $compileTimeArgs \
	-I"$JAVA_HOME/include/" \
	-I"$JAVA_HOME/include/$PLATFORM/" \
	-I"$baseDir/build/luau/VM/include/" \
	-I"$baseDir/build/luau/Compiler/include/" \
	
if [ "$MAKE_LUAU" == true ]; then
	"$CXX" -shared $buildDir/LuaBridge.o -o $OUTPUTNAME -L $buildDir -lLuau.Compiler -lLuau.Bytecode -lLuau.Ast -lLuau.VM -lLuau.Common $specialLinkArgs
fi

cd ..
