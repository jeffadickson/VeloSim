using System.Numerics;

namespace RandomDesigns;

/// <summary>Compute the answers here, before any simulator sees the tables.</summary>
static class LookupChecks
{
    public const string Failure = "RULE lookup ";
    public const string Start = "// begin lookup checks";
    public const string End = "// end lookup checks";

    readonly record struct Axis(int First, int Step, int Count)
    {
        public int At(int offset) => First + Step * offset;
        public override string ToString() => $"[{First}:{At(Count - 1)}]";
    }

    public static string Design(BigInteger seed, bool objects = false) =>
        $"// lookup checks, seed {seed}, with {(objects ? "mixed-records" : "lookups")}\nmodule t;\n{Block(new Choices(seed), objects: objects)}\nendmodule\n";

    // Dynamic storage needs a two-state partner. Keep the literal oracle
    // and the same failure/completion protocol as the fixed lookup checks.
    public static string ArrayRefs(BigInteger seed)
    {
        var random = new Choices(seed);
        int start = random.Between(1, 60000), delta = random.Between(1, 200);
        int slot = random.Between(0, 1), other = 1 - slot;
        int front = random.Between(1, 255);
        // Keep track of the original elements, independently of how a
        // particular deque implementation chooses to move its storage.
        int length = random.Between(5, 10), at = random.Between(1, length - 2);
        var queue = Enumerable.Range(start, length).ToList();
        string initial = string.Join(", ", queue);
        string Mismatch() => string.Join(" || ", queue.Select((value, i) => $"q[{i}] !== {value}"));
        queue.Insert(at, -1);
        queue[0] += delta;
        queue[at + 1] += 2 * delta;
        string inserted = Mismatch();
        queue.RemoveAt(1);
        queue[0] += 1;
        queue[at] += delta;
        string removed = Mismatch();
        int high = random.Between(1, 65535), low = random.Between(1, 65535);
        string prefix = $"{high:x4}{start:x4}ff008080{delta:x4}";
        return $$"""
            // lookup checks, seed {{seed}}, with array-refs
            module t;
              int data[], fifo[$], rows[][], i, seen;
              typedef bit [95:0] word_t;
              typedef struct packed {byte guard; word_t value; byte tail;} packet_t;
              packet_t packet, packets[2];
              word_t words[], observed_word, wide_queue[$];
              task automatic update_word(ref word_t a, ref word_t b);
                a[95:16] = 80'h{{prefix}};
                observed_word = b;
                b[15:0] = 16'h{{low:x4}};
              endtask
              task automatic copy_words(ref word_t retired, ref word_t q[$], input word_t incoming[$]);
                q = incoming;
                retired = '0;
              endtask
              task automatic replace_words(ref word_t original, ref word_t q[$]);
                q = {original, q[0]};
                original = '0;
              endtask
              int numbered[int], named[string];
              task automatic pair(ref int a, ref int b, output int observed);
                a += {{delta}}; observed = b; b += 1;
              endtask
              function automatic int mixed(ref int a, ref int live[], input int snapshot[]);
                a += {{delta}};
                mixed = live[{{slot}}] + snapshot[{{slot}}];
                live[{{slot}}] += 1;
              endfunction
              task automatic shift(ref int a, ref int q[$], output int observed);
                q.push_front({{front}});
                a += {{delta}}; observed = q[1]; q[1] += 1;
              endtask
              task automatic edit(ref int left, ref int right, ref int same, ref int q[$]);
                q.insert({{at}}, -1);
                left += {{delta}}; right += {{2 * delta}};
                if (q.size() !== {{length + 1}} || same !== {{start + at + 2 * delta}} || {{inserted}})
                  $display("RULE lookup queue insert %p", q);
                q.delete(1);
                left += 1; same += {{delta}};
                if (q.size() !== {{length}} || right !== {{start + at + 3 * delta}} || {{removed}})
                  $display("RULE lookup queue delete %p", q);
              endtask
              initial begin
                numbered[{{start}}] = {{front}}; numbered[{{start + 1}}] = {{start}}; i = {{start}};
                pair(numbered[i++], numbered[{{start}}], seen);
                if (seen !== {{front + delta}} || numbered[{{start}}] !== {{front + delta + 1}} ||
                    i !== {{start + 1}} || numbered[{{start + 1}}] !== {{start}})
                  $display("RULE lookup integer key %0d %0d %0d", seen, numbered[{{start}}], i);
                named["k{{start}}"] = {{start}};
                pair(named["k{{start}}"], named["k{{start}}"], seen);
                if (seen !== {{start + delta}} || named["k{{start}}"] !== {{start + delta + 1}})
                  $display("RULE lookup string key %0d %0d", seen, named["k{{start}}"]);
                data = new[2]; data[0] = {{start}}; data[1] = {{start}};
                i = {{slot}};
                pair(data[i++], data[{{slot}}], seen);
                if (seen !== {{start + delta}} || data[{{slot}}] !== {{start + delta + 1}} ||
                    data[{{other}}] !== {{start}} || i !== {{slot + 1}})
                  $display("RULE lookup dynamic alias %0d %0d %0d %0d", seen, data[0], data[1], i);
                seen = mixed(data[{{slot}}], data, data);
                if (seen !== {{2 * start + 3 * delta + 2}} || data[{{slot}}] !== {{start + 2 * delta + 2}})
                  $display("RULE lookup mixed arguments %0d %0d", seen, data[{{slot}}]);
                fifo.push_back({{start}});
                shift(fifo[0], fifo, seen);
                if (seen !== {{start + delta}} || fifo[0] !== {{front}} || fifo[1] !== {{start + delta + 1}})
                  $display("RULE lookup queue shift %0d %0d %0d", seen, fifo[0], fifo[1]);
                fifo = '{ {{initial}} };
                i = {{at}};
                edit(fifo[0], fifo[i++], fifo[{{at}}], fifo);
                if (i !== {{at + 1}} || fifo[{{at}}] !== {{start + at + 3 * delta}})
                  $display("RULE lookup queue return %0d %p", i, fifo);
                rows = new[1]; rows[0] = new[2]; rows[0][{{slot}}] = {{start}};
                i = 0;
                pair(rows[i++][{{slot}}], rows[0][{{slot}}], seen);
                if (seen !== {{start + delta}} || rows[0][{{slot}}] !== {{start + delta + 1}} || i !== 1)
                  $display("RULE lookup nested alias %0d %0d", seen, i);
                words = new[2]; words[0] = {{start}}; words[1] = {{start}};
                i = {{slot}};
                update_word(words[i++], words[{{slot}}]);
                if (i !== {{slot + 1}} || observed_word !== 96'h{{prefix}}{{start:x4}} ||
                    words[{{slot}}] !== 96'h{{prefix}}{{low:x4}} || words[{{other}}] !== {{start}})
                  $display("RULE lookup wide alias %h %h %0d", observed_word, words[{{slot}}], i);
                packet = {8'h5a, 96'd{{start}}, 8'ha5};
                update_word(packet.value, packet.value);
                if (observed_word !== 96'h{{prefix}}{{start:x4}} || packet !== 112'h5a{{prefix}}{{low:x4}}a5)
                  $display("RULE lookup wide field %h %h", observed_word, packet);
                packets[{{slot}}] = {8'h5a, 96'd{{front}}, 8'ha5}; packets[{{other}}] = '1; i = {{slot}};
                update_word(packets[i++].value, packets[{{slot}}].value);
                if (observed_word !== 96'h{{prefix}}{{front:x4}} || packets[{{slot}}] !== 112'h5a{{prefix}}{{low:x4}}a5 ||
                    packets[{{other}}] !== '1 || i !== {{slot + 1}})
                  $display("RULE lookup array field %h %h %0d", observed_word, packets[{{slot}}], i);
                wide_queue.push_back({{front}}); wide_queue.push_back({{start}});
                update_word(wide_queue[1], wide_queue[1]);
                if (observed_word !== 96'h{{prefix}}{{start:x4}} || wide_queue[1] !== 96'h{{prefix}}{{low:x4}})
                  $display("RULE lookup wide queue %h %h", observed_word, wide_queue[1]);
                copy_words(wide_queue[1], wide_queue, wide_queue);
                if (wide_queue.size() !== 2 || wide_queue[1] !== 96'h{{prefix}}{{low:x4}})
                  $display("RULE lookup queue copy %h", wide_queue[1]);
                replace_words(wide_queue[1], wide_queue);
                if (wide_queue.size() !== 2 || wide_queue[0] !== 96'h{{prefix}}{{low:x4}} || wide_queue[1] !== {{front}})
                  $display("RULE lookup queue replacement %h %h", wide_queue[0], wide_queue[1]);
                $display("LOOKUPS_DONE");
                $finish;
              end
            endmodule
            """ + "\n";
    }

    // Expected text is built from the chosen values, before writing any SV.
    static void Mixed(List<string> lines, Choices random, Axis rows, Axis cols, bool objects)
    {
        int tag = random.Between(1, 255), id = random.Between(1, 65535);
        string name = $"item {id}", weight = $"{random.Between(1, 99)}.5";
        string entry = $"'{{name:\"{name}\", weight:{weight}, data:'h{tag:x}}}";
        string box = $"'{{id:'h{id:x}, entry:{entry}}}";
        void Expect(string label, string operand, string expected, string format = "%p")
        {
            string literal = expected.Replace("\"", "\\\"");
            lines.Add($"    if ($sformatf(\"{format}\", {operand}) != \"{literal}\") $display(\"{Failure}{label} got %p expected {literal}\", {operand});");
        }
        List<string> declarations = [
            "`ifndef VERILATOR",
            "  typedef struct { string name; real weight; logic [7:0] data; } lookup_entry_t;",
            "  typedef struct { int id; lookup_entry_t entry; } lookup_box_t;",
            "  lookup_box_t lookup_box, lookup_copy;",
            $"  lookup_entry_t lookup_rows{rows}{cols};"
        ];
        if (objects)
        {
            declarations.Add($"  function automatic int lookup_calc(int x, int y = x + {id}, int z = x + y);");
            declarations.Add("    return z;");
            declarations.Add("  endfunction");
            declarations.Add("  int lookup_dest, lookup_acc, lookup_other;");
            declarations.Add("  typedef struct packed {byte guard; int value; byte tail;} lookup_guard_t;");
            declarations.Add("  lookup_guard_t lookup_guard, lookup_guards[2];");
            declarations.Add("  task automatic lookup_alias(ref int a, ref int b, output int seen);");
            declarations.Add($"    a += {id}; seen = b; b += 1;");
            declarations.Add("  endtask");
            declarations.Add("  function automatic int lookup_pair(ref int a, ref int b, input int prior = a);");
            declarations.Add($"    a += {tag}; b += 1; return a + prior;");
            declarations.Add("  endfunction");
            declarations.Add("  task automatic lookup_update(input int x, output int dst = lookup_dest, inout int acc = lookup_acc,");
            declarations.Add("                               input int delta = x + acc, input int amount = delta + x);");
            declarations.Add("    dst = amount; acc = acc + delta;");
            declarations.Add("  endtask");
            declarations.Add("  task automatic lookup_fixed(ref int a, ref int live[2], input int snapshot[2], output int seen);");
            declarations.Add($"    a += {tag}; seen = live[0] + snapshot[0]; live[0] += 1;");
            declarations.Add("  endtask");
            declarations.Add("  int lookup_src[2], lookup_dst[2], lookup_i, lookup_j;");
            declarations.Add("  task automatic lookup_slot(input int slot, output int dst = lookup_dst[slot],");
            declarations.Add("                             inout int src = lookup_src[slot], input int prior = src);");
            declarations.Add("    dst = prior + slot; src = prior + 1;");
            declarations.Add("  endtask");
            declarations.Add("  class LookupLeaf; int value, checksum;");
            declarations.Add("    virtual task bump(input int a, output int b, inout int c, input int d = a + value);");
            declarations.Add("      b = d; c += 1;");
            declarations.Add("    endtask");
            declarations.Add("    virtual function int score(int a, int b = a + value); return b + 1; endfunction");
            declarations.Add("    function int indirect(int a); return score(a); endfunction");
            declarations.Add($"    function new(int v, int step = v + {id}, int sum = step + v);");
            declarations.Add("      value = v; checksum = sum;");
            declarations.Add("    endfunction");
            declarations.Add("  endclass");
            declarations.Add("  class LookupChild extends LookupLeaf;");
            declarations.Add($"    string label_text = \"{name}\"; int total;");
            declarations.Add("    function new(int v, int n = v * 3); super.new(v); total = value + n; endfunction");
            declarations.Add("    function int score(int a, int b = a + total); return super.score(a,b) + total; endfunction");
            declarations.Add("    task bump(input int a, output int b, inout int c, input int d = a + total);");
            declarations.Add("      b = d + total; c += 2;");
            declarations.Add("    endtask");
            declarations.Add("    task adjust(input int x, output int dst, inout int acc, input int delta = x + acc + total);");
            declarations.Add("      dst = delta; acc = acc + x;");
            declarations.Add("    endtask");
            declarations.Add("    function int mix(int x, int y = x + total, int z = y + x); return z + value; endfunction");
            declarations.Add("  endclass");
            declarations.Add("  typedef struct { lookup_box_t box; LookupLeaf child; } lookup_link_t;");
            declarations.Add("  class LookupHolder; lookup_link_t link; endclass");
            declarations.Add("  LookupHolder lookup_holder;");
            declarations.Add("  LookupChild lookup_leaf; LookupLeaf lookup_base;");
            declarations.Add("  lookup_link_t lookup_link;");
            declarations.Add("  int lookup_counter, lookup_answer;");
            declarations.Add("  function automatic int lookup_take();");
            declarations.Add("    lookup_counter = lookup_counter + 1; return lookup_counter;");
            declarations.Add("  endfunction");
        }
        declarations.Add("`endif");
        lines.InsertRange(1, declarations);
        lines.Add("`ifndef VERILATOR");
        lines.Add($"    lookup_box = '{{{id}, '{{\"{name}\", {weight}, 8'h{tag:x}}}}};");
        lines.Add("    lookup_copy = lookup_box;");
        lines.Add("    lookup_box.entry.name = \"changed\";");
        lines.Add($"    row_idx = {rows.At(random.Below(rows.Count))}; col_idx = {cols.At(random.Below(cols.Count))};");
        lines.Add("    lookup_rows[row_idx][col_idx] = lookup_copy.entry;");
        Expect("mixed table", "lookup_rows[row_idx][col_idx]", entry);
        Expect("mixed", "lookup_copy", box);
        Expect("nested", "lookup_copy.entry", entry, "%0p");
        Expect("updated", "lookup_box", box.Replace(name, "changed"));
        if (objects)
        {
            lines.Add("    lookup_link.box = lookup_copy;");
            Expect("null handle", "lookup_link", $"'{{box:{box}, child:null}}");
            lines.Add($"    lookup_leaf = new({tag}, {id}); lookup_base = lookup_leaf;");
            lines.Add("    lookup_link.child = lookup_leaf;");
            string child = $"'{{label_text:\"{name}\", total:'h{tag + id:x}, value:'h{tag:x}, checksum:'h{2 * tag + id:x}}}";
            Expect("inherited", "lookup_base", child);
            Expect("leaf", "lookup_leaf", child, "%0p");
            lines.Add($"    lookup_counter = {tag - 1};");
            lines.Add("    lookup_leaf = new(lookup_take());");
            lines.Add($"    if (lookup_counter !== {tag}) $display(\"{Failure}call count got %0d expected {tag}\", lookup_counter);");
            Expect("direct default", "lookup_leaf",
                $"'{{label_text:\"{name}\", total:'h{4 * tag:x}, value:'h{tag:x}, checksum:'h{2 * tag + id:x}}}");
            lines.Add($"    lookup_base = new(lookup_counter++, {id});");
            lines.Add($"    if (lookup_counter !== {tag + 1}) $display(\"{Failure}increment count got %0d expected {tag + 1}\", lookup_counter);");
            Expect("overridden default", "lookup_base", $"'{{value:'h{tag:x}, checksum:'h{tag + id:x}}}");
            void CheckCall(string label, string expression, int expected, int count)
            {
                lines.Add($"    lookup_answer = {expression};");
                lines.Add($"    if (lookup_counter !== {count}) $display(\"{Failure}{label} count got %0d expected {count}\", lookup_counter);");
                lines.Add($"    if (lookup_answer !== {expected}) $display(\"{Failure}{label} result got %0d expected {expected}\", lookup_answer);");
            }
            int input = tag + 2;
            CheckCall("function", "lookup_calc(lookup_take())", 2 * input + id, input);
            CheckCall("method", "lookup_leaf.mix(lookup_counter++)", 2 * input + 5 * tag, input + 1);
            CheckCall("override", $"lookup_calc(lookup_counter++, {id})", input + 1 + id, input + 2);
            lines.Add("    lookup_calc(lookup_take()); lookup_leaf.mix(lookup_counter++);");
            lines.Add($"    if (lookup_counter !== {input + 4}) $display(\"{Failure}discard count got %0d expected {input + 4}\", lookup_counter);");
            // Defaults come from the declared handle type. Both calls run the child body.
            int start = input + 4;
            lines.Add("    lookup_base = lookup_leaf;");
            CheckCall("virtual base", "lookup_base.score(lookup_counter++)", start + 5 * tag + 1, start + 1);
            CheckCall("virtual child", "lookup_leaf.score(lookup_take())", start + 2 + 8 * tag + 1, start + 2);
            CheckCall("virtual explicit", $"lookup_base.score(lookup_counter++, {id})", id + 4 * tag + 1, start + 3);
            CheckCall("virtual indirect", "lookup_base.indirect(lookup_counter++)", start + 3 + 5 * tag + 1, start + 4);
            void CheckTask(string label, string variable, int expected)
            {
                lines.Add($"    if ({variable} !== {expected}) $display(\"{Failure}task {label} got %0d expected {expected}\", {variable});");
            }
            int x = start + 4;
            lines.Add($"    lookup_acc = {id}; lookup_other = {tag};");
            lines.Add("    lookup_update(lookup_counter++);");
            CheckTask("count", "lookup_counter", x + 1);
            CheckTask("output", "lookup_dest", 2 * x + id);
            CheckTask("inout", "lookup_acc", x + 2 * id);
            lines.Add($"    lookup_update(.x(lookup_take()), .dst(lookup_answer), .acc(lookup_other), .delta({id}));");
            CheckTask("named count", "lookup_counter", x + 2);
            CheckTask("named output", "lookup_answer", x + 2 + id);
            CheckTask("named inout", "lookup_other", tag + id);
            CheckTask("unchanged output", "lookup_dest", 2 * x + id);
            CheckTask("unchanged inout", "lookup_acc", x + 2 * id);
            lines.Add("    lookup_leaf.adjust(lookup_counter++, lookup_answer, lookup_other);");
            CheckTask("method count", "lookup_counter", x + 3);
            CheckTask("method output", "lookup_answer", x + 2 + 5 * tag + id);
            CheckTask("method inout", "lookup_other", x + 2 + tag + id);
            lines.Add("    lookup_base.bump(lookup_counter++, lookup_answer, lookup_other);");
            CheckTask("virtual count", "lookup_counter", x + 4);
            CheckTask("virtual output", "lookup_answer", x + 3 + 5 * tag);
            CheckTask("virtual inout", "lookup_other", x + 4 + tag + id);
            lines.Add($"    lookup_src[0] = {tag}; lookup_src[1] = {id}; lookup_i = 0; lookup_j = 0;");
            lines.Add("    lookup_slot(0, lookup_dst[lookup_i++], lookup_src[lookup_j++]);");
            CheckTask("output index", "lookup_i", 1);
            CheckTask("inout index", "lookup_j", 1);
            CheckTask("indexed output", "lookup_dst[0]", tag);
            CheckTask("indexed inout", "lookup_src[0]", tag + 1);
            CheckTask("neighbor", "lookup_src[1]", id);
            lines.Add("    lookup_slot(lookup_i++);");
            CheckTask("slot count", "lookup_i", 2);
            CheckTask("default slot output", "lookup_dst[1]", id + 1);
            CheckTask("default slot inout", "lookup_src[1]", id + 1);
            lines.Add($"    lookup_acc = {tag}; lookup_other = {tag};");
            lines.Add($"    lookup_guard = {{8'h5a, 32'd{tag}, 8'h65}};");
            lines.Add("    lookup_alias(lookup_guard.value, lookup_guard.value, lookup_answer);");
            CheckTask("packed read", "lookup_answer", tag + id);
            CheckTask("packed write", "lookup_guard.value", tag + id + 1);
            CheckTask("packed guard", "lookup_guard.guard", 90);
            CheckTask("packed tail", "lookup_guard.tail", 101);
            lines.Add("    lookup_guards[0] = lookup_guard; lookup_guards[1] = '1; lookup_i = 0;");
            lines.Add("    lookup_alias(lookup_guards[lookup_i++].value, lookup_guards[0].value, lookup_answer);");
            CheckTask("member read", "lookup_answer", tag + 2 * id + 1);
            CheckTask("member count", "lookup_i", 1);
            lines.Add("    lookup_guard = lookup_guards[0];");
            CheckTask("member write", "lookup_guard.value", tag + 2 * id + 2);
            lines.Add("    lookup_alias(lookup_acc, lookup_acc, lookup_answer);");
            CheckTask("alias read", "lookup_answer", tag + id);
            CheckTask("alias write", "lookup_acc", tag + id + 1);
            lines.Add("    lookup_alias(lookup_acc, lookup_other, lookup_answer);");
            CheckTask("distinct read", "lookup_answer", tag);
            CheckTask("distinct first", "lookup_acc", tag + 2 * id + 1);
            CheckTask("distinct second", "lookup_other", tag + 1);
            lines.Add($"    lookup_i = 0; lookup_src[0] = {id}; lookup_src[1] = {id};");
            lines.Add("    lookup_answer = lookup_pair(lookup_src[lookup_i++], lookup_src[0]);");
            CheckTask("ref result", "lookup_answer", 2 * id + tag + 1);
            CheckTask("ref count", "lookup_i", 1);
            CheckTask("ref element", "lookup_src[0]", id + tag + 1);
            CheckTask("ref neighbor", "lookup_src[1]", id);
            lines.Add($"    lookup_src[0] = {id};");
            lines.Add("    lookup_fixed(lookup_src[0], lookup_src, lookup_src, lookup_answer);");
            CheckTask("fixed snapshot", "lookup_answer", 2 * id + tag);
            CheckTask("fixed write", "lookup_src[0]", id + tag + 1);
            lines.Add("    lookup_holder = new; lookup_holder.link = lookup_link;");
            string link = $"'{{box:{box}, child:t::LookupChild}}";
            Expect("object member", "lookup_holder.link", link);
            Expect("object", "lookup_holder", $"'{{link:{link}}}");
        }
        lines.Add("`endif");
    }

    public static string Block(Choices random, bool standalone = true, bool objects = false)
    {
        // Each axis runs in declaration order. Choose opposite directions and
        // varying origins so that a transposition or a reversed range is visible.
        int step = random.Below(2) == 0 ? -1 : 1;
        var rows = new Axis(random.Between(-3, 3), step, random.Between(2, 4));
        var cols = new Axis(random.Between(-3, 3), -step, random.Between(2, 5));
        int count = rows.Count * cols.Count;
        var numbers = random.Some(Enumerable.Range(1, 120).ToArray(), count);
        for (int n = 0; n < count; n++) if (n == 0 || random.Below(2) == 0) numbers[n] = -numbers[n];
        var tags = random.Some(Enumerable.Range(1, 255).ToArray(), count);
        string Pattern(int length, Func<int, string> item) => "'{" + string.Join(", ", Enumerable.Range(0, length).Select(item)) + "}";
        string Matrix(Func<int, string> item) => Pattern(rows.Count, i => Pattern(cols.Count, j => item(i * cols.Count + j)));
        string Pair(int k) => $"'{{8'h{numbers[k] & 255:x}, 8'h{tags[k]:x}}}";
        List<string> lines = [
            Start,
            "  typedef struct packed { bit signed [7:0] delta; bit [7:0] tag_byte; } lookup_pair_t;",
            $"  localparam lookup_pair_t lookup_line{rows} = {Pattern(rows.Count, Pair)};",
            $"  localparam int lookup_int{rows}{cols} = {Matrix(k => numbers[k].ToString())};",
            $"  localparam lookup_pair_t lookup_grid{rows}{cols} = {Matrix(Pair)};",
            // Verilator 5.050 can crash compiling a variable index into an unpacked record constant.
            "`ifndef VERILATOR",
            "  typedef struct { bit [7:0] hi; bit [7:0] lo; } lookup_fields_t;",
            $"  localparam lookup_fields_t lookup_fields{rows}{cols} = {Matrix(Pair)};",
            $"  int lookup_r = {rows.First}, lookup_c = {cols.First};",
            "  int lookup_start = lookup_fields[lookup_r][lookup_c].lo;",
            "`endif",
            "  initial begin : check_lookups",
            "    int row_idx, col_idx, observed;"
        ];
        void Check(string label, string expr, int expected)
        {
            lines.Add($"    observed = {expr};");
            lines.Add($"    if (observed !== {expected}) $display(\"{Failure}{label} [%0d][%0d] got %0d expected {expected}\", row_idx, col_idx, observed);");
        }
        // Compare both ends and a sample of other cells to literals, never
        // to another table read or to a simulator's interpretation of a cast.
        foreach (int k in new[] { 0, count - 1 }.Concat(random.Some(Enumerable.Range(1, count - 2).ToArray(), 2)))
        {
            int i = k / cols.Count, j = k % cols.Count;
            lines.Add($"    row_idx = {rows.At(i)}; col_idx = {cols.At(j)};");
            Check("line", "lookup_line[row_idx].delta + 1", numbers[i] + 1);
            Check("int", "lookup_int[row_idx][col_idx]", numbers[k]);
            Check("record", "lookup_grid[row_idx][col_idx].delta + 1", numbers[k] + 1);
            Check("tag", "lookup_grid[row_idx][col_idx].tag_byte", tags[k]);
            lines.Add("`ifndef VERILATOR");
            Check("hi", "lookup_fields[row_idx][col_idx].hi", numbers[k] & 255);
            Check("lo", "lookup_fields[row_idx][col_idx].lo", tags[k]);
            string text = $"'{{hi:'h{numbers[k] & 255:x}, lo:'h{tags[k]:x}}}";
            lines.Add($"    if ($sformatf(\"%p\", lookup_fields[row_idx][col_idx]) != \"{text}\") $display(\"{Failure}format [%0d][%0d] got %p expected {text}\", row_idx, col_idx, lookup_fields[row_idx][col_idx]);");
            lines.Add("`endif");
        }
        // An invalid inner index can otherwise alias a valid cell in another row.
        lines.Add("`ifndef VERILATOR");
        lines.Add($"    row_idx = {rows.First}; col_idx = {cols.At(cols.Count)};");
        Check("bounds", "lookup_int[row_idx][col_idx]", 0);
        lines.Add($"    row_idx = {rows.First}; col_idx = {cols.First};");
        Check("startup", "lookup_start", tags[0]);
        Check("postincrement", "lookup_grid[row_idx++][col_idx++].tag_byte", tags[0]);
        Check("row once", "row_idx", rows.First + 1);
        Check("column once", "col_idx", cols.First + 1);
        lines.Add("`endif");
        Mixed(lines, random, rows, cols, objects);
        if (standalone) lines.Add("    $display(\"LOOKUPS_DONE\"); $finish;");
        lines.Add("  end");
        lines.Add(End);
        return string.Join("\n", lines);
    }
}
