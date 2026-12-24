// Strings longer than one machine word in the forms a class library uses, and names that a class hides from its package.
`define CHECK(got, want) if ((got) != (want)) begin $display("%0d: got '%s', expected '%s'", `__LINE__, got, want); fails++; end
package lib;
  int fails;
  function automatic string join_all(ref string parts[$]); join_all = {>>{parts}}; endfunction
  function string returned(); return "a returned long string"; endfunction
  function void report(string text); $display("package function called with %s", text); fails++; endfunction
  function int enabled(int level); return 0; endfunction
  class registry #(type T = int, string TNAME = "<unknown>");
    static function string type_name(); return TNAME; endfunction
    virtual function string name_or_default(); if (TNAME != "<unknown>") return TNAME; return "no name was given"; endfunction
    function string decorated(); return {TNAME, "#", TNAME}; endfunction
  endclass
  class base;
    string log_text = "object";
    virtual function void report(string text); log_text = {log_text, " ", text}; endfunction
    virtual function int enabled(int level); return level; endfunction
    function void own_call(int level); if (enabled(level)) report("own"); endfunction
  endclass
  class keyed #(type T = int) extends base; endclass
endpackage
package user;
  import lib::*;
  class derived extends keyed #(int);
    typedef registry #(derived, "derived_with_a_long_name") type_id;
    function void go(); if (enabled(1)) report("function"); else fails++; endfunction
    task go_later(int level); if (enabled(level)) report("task"); if (lib::enabled(1) != 0) fails++; endtask
  endclass
endpackage
module t;
  import lib::*; import user::*;
  class args;
    string list[$], table_[string]; int hits;
    function void scan(string match);
      int len = match.len();
      foreach (list[i]) if (list[i].len() >= len && list[i].substr(0, len - 1) == match) hits++;
    endfunction
  endclass
  initial begin
    derived::type_id id; registry #(int) plain; derived d; args a; string parts[$], text, fixed[2], open[];
    id = new; plain = new; d = new; a = new;
    `CHECK(derived::type_id::type_name(), "derived_with_a_long_name")
    `CHECK(id.name_or_default(), "derived_with_a_long_name")
    `CHECK(id.decorated(), "derived_with_a_long_name#derived_with_a_long_name")
    `CHECK(plain.name_or_default(), "no name was given")
    `CHECK((registry #(int)::type_name()), "<unknown>")

    text = join_all(parts); `CHECK(text, "")
    parts = '{"first long part, ", "second long part"};
    `CHECK(join_all(parts), "first long part, second long part")
    text = {>>{parts}}; `CHECK(text, "first long part, second long part")
    text = {>>{parts[1], "/", parts[0]}}; `CHECK(text, "second long part/first long part, ")

    a.list = '{"+LONG_OPTION_NAME=abc", "+LONG_OPTION_NAMES", "+LONG_OPTION"}; a.scan("+LONG_OPTION_NAME");
    if (a.hits != 2) begin $display("matched %0d options", a.hits); fails++; end
    `CHECK(a.list[0].substr(18, 20), "abc")
    `CHECK(a.list[2].tolower(), "+long_option")
    a.table_["key"] = "0123456789abcdefgh"; `CHECK(a.table_["key"].substr(1, 12).toupper(), "123456789ABC")
    fixed[1] = "abcdefghijklmnopq"; `CHECK(fixed[1].substr(3, 15), "defghijklmnop")
    open = new[2]; open[1] = "qwertyuiopasdf"; `CHECK(open[1].toupper(), "QWERTYUIOPASDF")
    `CHECK(returned().substr(2, 14), "returned long")
    text = {parts.pop_front(), "end"}; `CHECK(text, "first long part, end")
    if (parts.pop_back() != "second long part" || parts.size() != 0) begin $display("wrong pop"); fails++; end

    d.own_call(1); d.go(); d.go_later(1);
    `CHECK(d.log_text, "object own function task")
    if (fails == 0) $display("LIBSTRINGS_OK");
    $finish;
  end
endmodule
