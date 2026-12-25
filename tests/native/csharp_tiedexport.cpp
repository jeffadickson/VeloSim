extern "C" void set_enable(unsigned char on);
extern "C" void c_step(int n) { if (n % 8 == 3 || n % 8 == 6) set_enable(n % 8 == 3); }
