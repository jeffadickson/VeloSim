// VeloSim formal specification: a model that runs only the logic whose inputs changed ends in the same state as one that
// runs all of it (settle_members() and commits in native/compiler/cpp_codegen.cpp).
// The proof needs a few facts about each model: Sound and SoundCauses below. tools/SkippedLogic checks them on generated models.

module SkippedLogic {
  type Var = nat
  type State = map<Var, int>

  // A cell: a group of logic that runs as a whole. A latch also reads what it writes.
  datatype Cell = Cell(inputs: set<Var>, outputs: set<Var>, run: State -> State)

  ghost predicate Same(a: State, b: State, vars: set<Var>) {
    forall v :: v in vars ==> (v in a) == (v in b) && (v in a ==> a[v] == b[v])
  }

  // The lists are complete: a cell changes only what it writes, and depends only on what it reads.
  ghost predicate Listed(c: Cell) {
    && (forall s: State, v :: v !in c.outputs ==> (v in c.run(s)) == (v in s) && (v in s ==> c.run(s)[v] == s[v]))
    && (forall s: State, t: State :: Same(s, t, c.inputs) ==> Same(c.run(s), c.run(t), c.outputs))
    && (forall s: State :: c.run(c.run(s)) == c.run(s))
  }

  ghost predicate Settled(c: Cell, s: State) { c.run(s) == s }

  // What has to hold for a model. Marks[i] are the cells that cell i may mark, by variable.
  ghost predicate Sound(cells: seq<Cell>) {
    && (forall i :: 0 <= i < |cells| ==> Listed(cells[i]))
    // A variable has one writer, and those who read it come after it.
    && (forall i, j :: 0 <= i < |cells| && 0 <= j < |cells| && i != j ==> cells[i].outputs !! cells[j].outputs)
    && (forall i, j :: 0 <= i < j < |cells| ==> cells[j].outputs !! cells[i].inputs)
  }

  ghost function Changed(a: State, b: State): iset<Var> {
    iset v: Var | (v in a) != (v in b) || (v in a && a[v] != b[v])
  }

  // The marks after some variables changed: every cell that reads one of them has to be among them. More do no harm.
  ghost predicate Marked(cells: seq<Cell>, before: set<nat>, after: set<nat>, changed: iset<Var>) {
    before <= after && forall i :: 0 <= i < |cells| && (exists v :: v in cells[i].inputs && v in changed) ==> i in after
  }

  ghost predicate Ready(cells: seq<Cell>, s: State, marks: set<nat>) {
    forall i :: 0 <= i < |cells| && i !in marks ==> Settled(cells[i], s)
  }

  lemma Equal(a: State, b: State)
    requires forall v: Var :: (v in a) == (v in b) && (v in a ==> a[v] == b[v])
    ensures a == b
  { assert a.Keys == b.Keys by { forall v ensures v in a.Keys <==> v in b.Keys {} } }

  // A cell stays settled while nothing that it reads or writes changes.
  lemma StaysSettled(c: Cell, s: State, t: State)
    requires Listed(c) && Settled(c, s) && Same(s, t, c.inputs) && Same(s, t, c.outputs)
    ensures Settled(c, t)
  {
    forall v: Var ensures (v in c.run(t)) == (v in t) && (v in t ==> c.run(t)[v] == t[v]) {
      if v in c.outputs { assert Same(c.run(s), c.run(t), c.outputs); }
    }
    Equal(c.run(t), t);
  }

  // Registers, inputs and other variables that no cell writes change. If their readers are marked, nothing is missed.
  lemma ChangeFromOutside(cells: seq<Cell>, s: State, t: State, before: set<nat>, after: set<nat>)
    requires Sound(cells) && Ready(cells, s, before) && Marked(cells, before, after, Changed(s, t))
    requires forall i :: 0 <= i < |cells| ==> Same(s, t, cells[i].outputs)
    ensures Ready(cells, t, after)
  {
    forall i | 0 <= i < |cells| && i !in after ensures Settled(cells[i], t) {
      assert Same(s, t, cells[i].inputs) by {
        forall v | v in cells[i].inputs ensures v !in Changed(s, t) {}
      }
      StaysSettled(cells[i], s, t);
    }
  }

  function RunAll(cells: seq<Cell>, s: State, from: nat): State
    requires from <= |cells|
    decreases |cells| - from
  { if from == |cells| then s else RunAll(cells, cells[from].run(s), from + 1) }

  // _settle_after() with checks. `mark` stands for the comparisons after each cell.
  method Settle(cells: seq<Cell>, s: State, marks: set<nat>, mark: (nat, State, State, set<nat>) -> set<nat>) returns (t: State)
    requires Sound(cells) && Ready(cells, s, marks)
    requires forall i, a, b, m :: 0 <= i < |cells| ==> Marked(cells, m, mark(i, a, b, m) + {i}, Changed(a, b))
    ensures t == RunAll(cells, s, 0)            // as if all logic had run
    ensures Ready(cells, t, {})                 // and nothing is left to do
  {
    t := s;
    var run := marks;
    var i := 0;
    while i < |cells|
      invariant i <= |cells|
      invariant RunAll(cells, t, i) == RunAll(cells, s, 0)
      invariant forall j :: 0 <= j < i ==> Settled(cells[j], t)
      invariant forall j :: i <= j < |cells| && j !in run ==> Settled(cells[j], t)
    {
      if i in run {
        var old_ := t;
        t := cells[i].run(old_);
        run := mark(i, old_, t, run);
        Step(cells, i, old_, t, run);
      }
      i := i + 1;
    }
  }

  lemma Step(cells: seq<Cell>, i: nat, s: State, t: State, run: set<nat>)
    requires Sound(cells) && i < |cells| && t == cells[i].run(s)
    requires forall j :: 0 <= j < |cells| && (exists v :: v in cells[j].inputs && v in Changed(s, t)) ==> j in run + {i}
    ensures forall j :: 0 <= j < i && Settled(cells[j], s) ==> Settled(cells[j], t)
    ensures Settled(cells[i], t)
    ensures forall j :: i < j < |cells| && j !in run && Settled(cells[j], s) ==> Settled(cells[j], t)
  {
    assert Listed(cells[i]);
    forall v | v in Changed(s, t) ensures v in cells[i].outputs {}
    forall j | 0 <= j < |cells| && j != i && (j < i || j !in run) && Settled(cells[j], s) ensures Settled(cells[j], t) {
      forall v | v in cells[j].outputs ensures v !in Changed(s, t) { assert cells[i].outputs !! cells[j].outputs; }
      forall v | v in cells[j].inputs ensures v !in Changed(s, t) {
        if v in Changed(s, t) { if j < i { assert cells[i].outputs !! cells[j].inputs; } else { assert j in run + {i}; } }
      }
      StaysSettled(cells[j], s, t);
    }
  }

  // ---- The plain version: no comparisons. A cell runs if one of its causes (clocks, inputs, processes) has come.

  // origin[v]: the causes that can change a variable from outside. causes[i]: those of a cell.
  ghost predicate SoundCauses(cells: seq<Cell>, causes: seq<set<nat>>, origin: Var -> set<nat>) {
    && |causes| == |cells|
    && (forall i, v :: 0 <= i < |cells| && v in cells[i].inputs ==> origin(v) <= causes[i])
    && (forall i, j, v :: 0 <= i < |cells| && 0 <= j < |cells| && i != j && v in cells[i].outputs && v in cells[j].inputs ==> causes[i] <= causes[j])
  }

  ghost function Due(causes: seq<set<nat>>, moved: set<nat>): set<nat> { set i | 0 <= i < |causes| && causes[i] * moved != {} }

  // What runs because of its causes holds every cell that a change from outside reaches,
  lemma DueAtFirst(cells: seq<Cell>, before: State, s: State, causes: seq<set<nat>>, origin: Var -> set<nat>, moved: set<nat>)
    requires Sound(cells) && SoundCauses(cells, causes, origin)
    requires Ready(cells, before, {}) && (forall i :: 0 <= i < |cells| ==> Same(before, s, cells[i].outputs))
    requires forall v :: v in Changed(before, s) ==> origin(v) * moved != {}
    ensures Ready(cells, s, Due(causes, moved))
  {
    forall j | 0 <= j < |cells| && (exists v :: v in cells[j].inputs && v in Changed(before, s)) ensures j in Due(causes, moved) {
      var v :| v in cells[j].inputs && v in Changed(before, s);
      var c :| c in origin(v) * moved;
      assert c in causes[j] * moved;
    }
    ChangeFromOutside(cells, before, s, {}, Due(causes, moved));
  }

  // and every cell that reads what one of them changes.
  lemma DueLater(cells: seq<Cell>, i: nat, s: State, causes: seq<set<nat>>, origin: Var -> set<nat>, moved: set<nat>)
    requires Sound(cells) && SoundCauses(cells, causes, origin) && i < |cells| && i in Due(causes, moved)
    ensures forall j :: 0 <= j < |cells| && (exists v :: v in cells[j].inputs && v in Changed(s, cells[i].run(s))) ==> j in Due(causes, moved) + {i}
  {
    assert Listed(cells[i]);
    forall j | 0 <= j < |cells| && j != i && (exists v :: v in cells[j].inputs && v in Changed(s, cells[i].run(s))) ensures j in Due(causes, moved) {
      var v :| v in cells[j].inputs && v in Changed(s, cells[i].run(s));
      assert v in cells[i].outputs;
      var c :| c in causes[i] * moved;
      assert c in causes[j] * moved;
    }
  }

  method SettlePlain(cells: seq<Cell>, before: State, s: State, causes: seq<set<nat>>, origin: Var -> set<nat>, moved: set<nat>) returns (t: State)
    requires Sound(cells) && SoundCauses(cells, causes, origin)
    requires Ready(cells, before, {}) && (forall i :: 0 <= i < |cells| ==> Same(before, s, cells[i].outputs))
    requires forall v :: v in Changed(before, s) ==> origin(v) * moved != {}
    ensures t == RunAll(cells, s, 0)
    ensures Ready(cells, t, {})
  {
    t := s;
    var i := 0;
    ghost var due := Due(causes, moved);
    DueAtFirst(cells, before, s, causes, origin, moved);
    while i < |cells|
      invariant i <= |cells|
      invariant RunAll(cells, t, i) == RunAll(cells, s, 0)
      invariant forall j :: 0 <= j < i ==> Settled(cells[j], t)
      invariant forall j :: i <= j < |cells| && j !in due ==> Settled(cells[j], t)
    {
      if causes[i] * moved != {} {
        assert i in due;
        DueLater(cells, i, t, causes, origin, moved);
        Step(cells, i, t, cells[i].run(t), due);
        t := cells[i].run(t);
      }
      i := i + 1;
    }
  }

  // Two writers break it: with a second cell that overwrites v, running only the first one leaves another value.
  lemma TwoWritersMissAnUpdate()
    ensures var a := Cell({1}, {0}, s => if 1 in s then s[0 := s[1]] else s);
            var b := Cell({0, 2}, {0}, (s: State) => if 2 in s && s[2] != 0 then s[0 := 7] else s);
            var s: State := map[0 := 7, 1 := 5, 2 := 1];
            a.run(s) != RunAll([a, b], s, 0)      // only a was marked, because only 1 changed
  {
    var a := Cell({1}, {0}, s => if 1 in s then s[0 := s[1]] else s);
    var b := Cell({0, 2}, {0}, (s: State) => if 2 in s && s[2] != 0 then s[0 := 7] else s);
    var s: State := map[0 := 7, 1 := 5, 2 := 1];
    assert a.run(s)[0] == 5;
    assert RunAll([a, b], s, 0) == RunAll([a, b], a.run(s), 1) == RunAll([a, b], b.run(a.run(s)), 2) == b.run(a.run(s));
    assert b.run(a.run(s))[0] == 7;
  }
}
