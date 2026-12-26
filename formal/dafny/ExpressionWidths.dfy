// VeloSim formal specification: how the width and sign of an expression follow from its operands and its context
// (IEEE 1800-2023 11.6.1 and 11.8), for csharp/src/Vfe/Uhdm of velosim-frontend:
//   GatherOperands and ApplyContext      two passes that work out constant expressions: Gather and Apply below
//   TakesContextWidth, LowerConcatList   when {x} may be replaced by x: TakesContextWidth and OneItem below
// Values are two-state. Their bits are the number 0 <= v < 2^width.

module ExpressionWidths {
  function Pow2(n: nat): nat
    ensures Pow2(n) > 0
  { if n == 0 then 1 else 2 * Pow2(n - 1) }

  lemma Pow2Grows(a: nat, b: nat)
    requires a <= b
    ensures Pow2(a) <= Pow2(b)
  { if a < b { Pow2Grows(a, b - 1); } }

  datatype Type = Type(width: nat, signed: bool)

  datatype Unary = Plus | Minus | Not
  datatype Binary = Add | Sub | Mul | Div | Mod | And | Or | Xor | Xnor
  datatype Left = ShiftLeft | ShiftRight | ArithmeticRight | Power   // Only the left operand takes the context.

  datatype Expr =
    | Own(t: Type, bits: nat)          // a name, literal, select, concatenation, cast, comparison: nothing around it matters
    | One(u: Unary, e: Expr)
    | Two(b: Binary, l: Expr, r: Expr)
    | By(s: Left, x: Expr, amount: nat)
    | Choose(first: bool, l: Expr, r: Expr)

  ghost predicate Valid(e: Expr) {
    match e
    case Own(t, bits) => t.width > 0 && bits < Pow2(t.width)
    case One(_, x) => Valid(x)
    case Two(_, l, r) => Valid(l) && Valid(r)
    case By(_, x, _) => Valid(x)
    case Choose(_, l, r) => Valid(l) && Valid(r)
  }

  function Max(a: nat, b: nat): nat { if a < b then b else a }

  function Join(l: Type, r: Type): Type { Type(Max(l.width, r.width), l.signed && r.signed) }

  // The width and sign of an expression on its own.
  function TypeOf(e: Expr): Type {
    match e
    case Own(t, _) => t
    case One(_, x) => TypeOf(x)
    case Two(_, l, r) => Join(TypeOf(l), TypeOf(r))
    case By(_, x, _) => TypeOf(x)
    case Choose(_, l, r) => Join(TypeOf(l), TypeOf(r))
  }

  // The operands that the context reaches, and whether each is signed.
  ghost function Reached(e: Expr): set<Type> {
    match e
    case Own(t, _) => {t}
    case One(_, x) => Reached(x)
    case Two(_, l, r) => Reached(l) + Reached(r)
    case By(_, x, _) => Reached(x)
    case Choose(_, l, r) => Reached(l) + Reached(r)
  }

  // The standard's wording: the largest of the widths, and signed only if every operand is.
  ghost predicate LargestAndAllSigned(operands: set<Type>, t: Type) {
    && (forall o :: o in operands ==> o.width <= t.width)
    && (exists o :: o in operands && o.width == t.width)
    && (t.signed <==> forall o :: o in operands ==> o.signed)
  }

  lemma TypeIsTheStandards(e: Expr)
    ensures LargestAndAllSigned(Reached(e), TypeOf(e))
  {
    match e
    case Own(t, _) => assert t in Reached(e);
    case One(_, x) => TypeIsTheStandards(x);
    case Two(_, l, r) => TypeIsTheStandards(l); TypeIsTheStandards(r); Both(Reached(l), Reached(r), TypeOf(l), TypeOf(r));
    case By(_, x, _) => TypeIsTheStandards(x);
    case Choose(_, l, r) => TypeIsTheStandards(l); TypeIsTheStandards(r); Both(Reached(l), Reached(r), TypeOf(l), TypeOf(r));
  }

  lemma Both(a: set<Type>, b: set<Type>, l: Type, r: Type)
    requires LargestAndAllSigned(a, l) && LargestAndAllSigned(b, r)
    ensures LargestAndAllSigned(a + b, Join(l, r))
  {
    var x :| x in a && x.width == l.width;
    var y :| y in b && y.width == r.width;
    assert x in a + b && y in a + b;
    if !l.signed { var c :| c in a && !c.signed; assert c in a + b; }
    if !r.signed { var c :| c in b && !c.signed; assert c in a + b; }
  }

  // ---- Values ----

  function Extend(t: Type, bits: nat, width: nat, signed: bool): nat
    requires 0 < t.width <= width && bits < Pow2(t.width)
    ensures Extend(t, bits, width, signed) < Pow2(width)
  {
    Pow2Grows(t.width, width);
    if signed && bits >= Pow2(t.width - 1) then bits + (Pow2(width) - Pow2(t.width)) else bits
  }

  // The operators themselves, at a width and sign that are already settled. The proofs hold for any such functions, so
  // they say nothing about them except that the result has that width.
  type Operators = o: AnyOperators | o.Fits() witness *
  datatype AnyOperators = AnyOperators(one: (Unary, Type, nat) -> nat, two: (Binary, Type, nat, nat) -> nat, shift: (Left, Type, nat, nat) -> nat) {
    ghost predicate Fits() {
      && (forall u, t: Type, a :: one(u, t, a) < Pow2(t.width))
      && (forall b, t: Type, x, y :: two(b, t, x, y) < Pow2(t.width))
      && (forall s, t: Type, x, n :: shift(s, t, x, n) < Pow2(t.width))
    }
  }

  // The standard: the final width and sign go down to every operand that the context reaches.
  function Value(o: Operators, e: Expr, t: Type): nat
    requires Valid(e) && TypeOf(e).width <= t.width
    ensures Value(o, e, t) < Pow2(t.width)
  {
    match e
    case Own(own, bits) => Extend(own, bits, t.width, t.signed)
    case One(u, x) => o.one(u, t, Value(o, x, t))
    case Two(b, l, r) => o.two(b, t, Value(o, l, t), Value(o, r, t))
    case By(s, x, n) => o.shift(s, t, Value(o, x, t), n)
    case Choose(first, l, r) => if first then Value(o, l, t) else Value(o, r, t)
  }

  // ---- The front end's two passes ----

  datatype Item = Item(t: Type, bits: nat)

  // Lists the operands once, left to right, and finds the type. The branch that isn't taken adds only its type.
  function Gather(e: Expr): (r: (seq<Item>, Type)) {
    match e
    case Own(t, bits) => ([Item(t, bits)], t)
    case One(_, x) => Gather(x)
    case Two(_, l, r) => var a := Gather(l); var b := Gather(r); (a.0 + b.0, Join(a.1, b.1))
    case By(_, x, n) => var a := Gather(x); (a.0 + [Item(Type(32, false), n)], a.1)
    case Choose(first, l, r) =>
      var a := Gather(if first then l else r);
      ([Item(Type(1, false), if first then 1 else 0)] + a.0, Join(a.1, TypeOf(if first then r else l)))
  }

  // Reads the list again at the final type. The second result is the position after the operands of e.
  function Apply(o: Operators, e: Expr, t: Type, list: seq<Item>, next: nat): (nat, nat)
    requires Valid(e) && TypeOf(e).width <= t.width
    requires Holds(e, list, next)
    ensures Apply(o, e, t, list, next) == (Value(o, e, t), next + |Gather(e).0|)
  {
    match e
    case Own(own, bits) =>
      assert list[next] == Gather(e).0[0];
      (Extend(list[next].t, list[next].bits, t.width, t.signed), next + 1)
    case One(u, x) => var a := Apply(o, x, t, list, next); (o.one(u, t, a.0), a.1)
    case Two(b, l, r) =>
      assert Holds(l, list, next) by { Prefix(Gather(l).0, Gather(r).0, list, next); }
      var x := Apply(o, l, t, list, next);
      assert Holds(r, list, x.1) by { Suffix(Gather(l).0, Gather(r).0, list, next); }
      var y := Apply(o, r, t, list, x.1);
      (o.two(b, t, x.0, y.0), y.1)
    case By(s, x, n) =>
      assert Holds(x, list, next) by { Prefix(Gather(x).0, [Item(Type(32, false), n)], list, next); }
      var a := Apply(o, x, t, list, next);
      assert list[a.1] == [Item(Type(32, false), n)][0] by { Suffix(Gather(x).0, [Item(Type(32, false), n)], list, next); }
      (o.shift(s, t, a.0, list[a.1].bits), a.1 + 1)
    case Choose(first, l, r) =>
      var head := [Item(Type(1, false), if first then 1 else 0)];
      var taken := if first then l else r;
      assert list[next] == head[0] && Holds(taken, list, next + 1) by {
        Prefix(head, Gather(taken).0, list, next);
        Suffix(head, Gather(taken).0, list, next);
      }
      if list[next].bits != 0 then Apply(o, l, t, list, next + 1) else Apply(o, r, t, list, next + 1)
  }

  ghost predicate At(part: seq<Item>, list: seq<Item>, next: nat) {
    next + |part| <= |list| && forall i {:trigger part[i]} :: 0 <= i < |part| ==> list[next + i] == part[i]
  }
  ghost predicate Holds(e: Expr, list: seq<Item>, next: nat) { At(Gather(e).0, list, next) }

  lemma Prefix(a: seq<Item>, b: seq<Item>, list: seq<Item>, next: nat)
    requires At(a + b, list, next)
    ensures At(a, list, next)
  { forall i | 0 <= i < |a| ensures list[next + i] == a[i] { assert (a + b)[i] == a[i]; } }

  lemma Suffix(a: seq<Item>, b: seq<Item>, list: seq<Item>, next: nat)
    requires At(a + b, list, next)
    ensures At(b, list, next + |a|)
  { forall i | 0 <= i < |b| ensures list[next + |a| + i] == b[i] { assert (a + b)[|a| + i] == b[i]; } }

  lemma GatherFindsTheType(e: Expr)
    ensures Gather(e).1 == TypeOf(e)
  {}

  // What TryEvalContextBits returns is the standard's value in a context of that width.
  method Evaluate(o: Operators, e: Expr, context: nat) returns (value: nat, t: Type)
    requires Valid(e)
    ensures t == Type(Max(TypeOf(e).width, context), TypeOf(e).signed)
    ensures value == Value(o, e, t)
  {
    GatherFindsTheType(e);
    var all := Gather(e);
    t := Type(Max(all.1.width, context), all.1.signed);
    value := Apply(o, e, t, all.0, 0).0;
  }

  // ---- {x} ----

  // Whether bits of the result depend on the width around it. The front end answers yes for some operators that don't.
  predicate TakesContextWidth(e: Expr) {
    match e
    case Own(_, _) => false
    case One(_, _) | Two(_, _, _) | By(_, _, _) => true
    case Choose(_, l, r) => TakesContextWidth(l) || TakesContextWidth(r)
  }

  lemma WidthDoesNotMatter(o: Operators, e: Expr, width: nat)
    requires Valid(e) && !TakesContextWidth(e) && TypeOf(e).width <= width
    ensures Value(o, e, Type(width, false)) == Value(o, e, Type(TypeOf(e).width, false))
  {
    match e
    case Own(_, _) =>
    case Choose(first, l, r) => WidthDoesNotMatter(o, l, width); WidthDoesNotMatter(o, r, width);
      WidthDoesNotMatter(o, l, TypeOf(e).width); WidthDoesNotMatter(o, r, TypeOf(e).width);
  }

  // A concatenation of one item: unsigned, with the item's own width and value.
  function OneItem(o: Operators, e: Expr): Expr
    requires Valid(e)
  { Own(Type(TypeOf(e).width, false), Value(o, e, TypeOf(e))) }

  // {x} may be written as x if x is unsigned and doesn't take the width around it, whatever the context.
  lemma BracesMayGo(o: Operators, e: Expr, context: Type)
    requires Valid(e) && !TakesContextWidth(e) && !TypeOf(e).signed && TypeOf(e).width > 0
    requires TypeOf(e).width <= context.width && !context.signed   // {x} is unsigned, so everything around it is
    ensures TypeOf(OneItem(o, e)) == TypeOf(e)
    ensures Value(o, OneItem(o, e), context) == Value(o, e, context)
  { WidthDoesNotMatter(o, e, context.width); }

  // A signed x needs them: {4'sb1000} is 8 in 8 bits, where it makes everything unsigned, but 4'sb1000 can be 'hf8.
  lemma SignedNeedsBraces(o: Operators)
    ensures Valid(Own(Type(4, true), 8)) && !TakesContextWidth(Own(Type(4, true), 8))
    ensures Value(o, OneItem(o, Own(Type(4, true), 8)), Type(8, false)) == 8
    ensures Value(o, Own(Type(4, true), 8), Type(8, true)) == 0xf8
  { assert Pow2(3) == 8 && Pow2(4) == 16 && Pow2(5) == 32 && Pow2(6) == 64 && Pow2(7) == 128 && Pow2(8) == 256; }
}
