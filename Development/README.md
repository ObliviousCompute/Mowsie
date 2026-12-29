# 🪄 Conjurers 🪄

***Reality is perception. Perception is reality.***

Every Mowsie runs its own C++ engine called the [**Relic**](./Relic/).

Observer modules provide a window into the Relic. [**Mowsie**](../README.md) currently has two Observers, one written in [**Kotlin**](./ObserverAPK/) and the other in [**C++**](./ObserverC++/).

---

## 🔮 Architecture 🔮

![The Relic: a faceted Prism inside the Shell, with the Oblivious Core at its center.](./Artifacts/Relic.jpg)

> *A Prism is composed of Facets. Each Facet reflects a Mowsie’s local view of Oblivion.*

<details>
<summary>What is Salt?</summary>

**Salt** is the unit of value in a **Field**. Whoever creates the Field names its currency and sets the total supply. In **Bob’s Donuts**, one unit of Salt is one Sprinkle.

Alice sends Charlie **6 Sprinkles** to pick up a maple bar for her. Her Relic signs a transfer called a **Quark**. If Charlie’s Relic accepts the Quark, Alice’s balance falls by six and Charlie’s rises by six in his local copy of the Field.

The Field’s **Singularity** records those balances and the evidence behind them. The total supply, or **Mass**, stays the same.

</details>

<details>
<summary>Payments versus messaging</summary>

A **Quark** moves Salt. Its signature lets each Relic verify the transfer, but anyone who sees the Quark can read its memo.

A **Worm** carries a private conversation. The **Worm Head** holds a rolling window of encrypted messages. Sharing the Worm’s address tells someone where to look. Sending them a **Scale** gives them access.

</details>

<details>
<summary>What makes a Scribe different?</summary>

A **Scribe** is a Mowsie that helps others find one another. It also caches evidence and relays traffic. You can still send Salt and chat while running a Scribe.

A Scribe can pass a Quark along. Only your own Relic decides whether to accept it.

</details>

<details>
<summary>Oh no! A bad Mowsie double-spent!</summary>

A Mowsie has **6 Sprinkles** and signs two different payments for all six from the same starting state. That’s **equivocation**. Receiving the same payment twice doesn’t count.

The two conflicting signed payments provide a compact proof called **AntiMatter**. Neither payment wins just because it arrived first.

If a Relic can match the proof to a payment it accepted and recover the Salt, it reverses that payment and puts the recovered Salt in **Escrow**. It commits the corrected state locally through **Collapse**. If the evidence or Salt is missing, settlement has to wait.

</details>

---

🧭 [**`EXIT`**](../README.md)***...***

---

[**`Apache 2.0`**](../LICENSE)`∙`[**`Notice`**](../NOTICE.md)
