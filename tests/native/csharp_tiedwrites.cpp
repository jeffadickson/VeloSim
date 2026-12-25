extern "C" void c_enable(int n, unsigned char* on) { *on = n >= 8 && n % 2 == 0; }
