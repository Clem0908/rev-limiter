compile: rev-limiter.exe
	x86_64-w64-mingw32-gcc -o rev-limiter.exe rev-limiter.c -lws2_32 -mwindows
