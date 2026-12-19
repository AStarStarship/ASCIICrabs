# Group Automata Theorem

Script, and all formal intelligence, can be recursively defined as follows:

* Let an **automata** be composed of concurrent **automatons**.
* Let a **Chinese Room** be an *Abstract Stack Machine (ASM)* able to reset to the **initial state** and run **automata** with **Script Operations** indexed by a single *Unicode character*.
* Let **A** be a set of states in a *state machine* that composes a **Chinese Room**.
* Let **B** be a set of *abstract parameters* in the form of a *IUA stream* of **ASCII Data Types**.
* Let * be an *abstract binary operation* on sets **A** and **B**.
* Let **on** be a set of states where a **Chinese Room** is accepting **words**.
* While in the **on** state, **A** = **A** * **B**.
* Syntax changes semantics, thus **A** has no *commutative property*.
* **A** has a **Reset Operation** that returns it to the initial state, and the
  reset is a *right zero* for the state: (**A** * **B**) * **Reset** = **A**0, the
  initial state. Reset is a single distinguished element, not a per-state inverse,
  so the structure is a **monoid with reset** (a *Reset Monoid*), not a group.
* All *ASMs* have *total function*.
* **Conclusion**: **A** has *totality*, *associativity*, an *identity*, and a
  *reset*, but no *commutativity*, so **A** is a **monoid with reset** — a
  **Reset Monoid** — which is the structure the name **Group Automata** refers to
  in the weaker, monoid sense: **Many robots acting as one**:
  * *Group Automata*
    * **组自动机**
    * *Zǔ zìdòng jī*
  * *Many robots acting as one*
    * *许多机器人作为一个*
    * *Xǔduō jīqìrén zuòwéi yīgè*
