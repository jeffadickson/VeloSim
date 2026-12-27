// %p of a row of an array of enumerations, and of its elements.
interface holder;
  typedef enum logic [2:0] {IDLE, BUSY, DONE} state_t;
  state_t table_[2][3] = '{'{IDLE, BUSY, DONE}, '{DONE, DONE, IDLE}};
endinterface

module csharp_enumrows;
  typedef enum logic [2:0] {A, B, C} e_t;
  typedef enum {LOW = -1, ZERO, HIGH} level_t;
  typedef enum logic [69:0] {SMALL = 1, LARGE = 70'h20_0000_0000_0000_0001} wide_t;
  e_t rows[2][3] = '{'{A, B, C}, '{default: B}};
  e_t deep[2][2][2] = '{'{'{A, B}, '{C, C}}, '{'{B, A}, '{C, B}}};
  e_t [1:0] packed_[2][2];
  level_t levels[1:0][2:1] = '{'{LOW, ZERO}, '{HIGH, LOW}};
  wide_t wide[2][2] = '{'{SMALL, LARGE}, '{LARGE, LARGE}};
  holder h();
  int at = 1;
  initial begin
    packed_[0][0] = {A, B}; packed_[0][1] = {B, C}; packed_[1][0] = {C, C}; packed_[1][1] = {A, A};
    $display("%p", rows[0]);
    $display("%p %p", rows[at], rows[0][at]);
    $display("%p | %p | %p", deep[1], deep[1][at], deep[at][0][0]);
    $display("%p | %p", packed_[0], packed_[at][0]);
    $display("%p | %p", levels[1], levels[at][2]);
    $display("%p", wide[0]);
    $display("%p", h.table_[at]);
    $display("%s", $sformatf("%p", rows[1]));
    $finish;
  end
endmodule
