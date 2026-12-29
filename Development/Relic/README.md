# The Relic

[Conjurers](../README.md) · [Kotlin Observer](../ObserverAPK/) · [C++ Observer](../ObserverC++/)

Both Observers run the same C++ engine. Each Relic decides locally what to accept.

## Following a payment

> *Alice sends Charlie 6 Sprinkles for a maple bar. What happens next?*

- **Shell** receives the signed transfer, called a **Quark**, either directly or through a relay.
- **Prism** holds Charlie’s local view of **Bob’s Donuts**, the Field where Sprinkles are the currency.
- **Core** checks the Quark against the Field’s rules and current state.
- **Shell** forwards the admissible Quark to Charlie’s Scribes.
- **Scribes** repeat the same process. Each projects the Quark to its local Origins etched into the Field’s Facet.

*Each Prism that finds the transfer admissible updates its Singularity.*

A **Field** defines a currency. Its [**Singularity**](./Core/Void/Singularity/) records the current balances and the evidence behind them.

## 🧭 Explore the source 🧭

| To work on | Start here |
| :--- | :--- |
| Android screens and gestures | [RelicPanel.kt](../ObserverAPK/app/src/main/java/com/mowsie/app/RelicPanel.kt) |
| Kotlin and C++ calls | [Relic.kt](../ObserverAPK/app/src/main/java/com/mowsie/app/Relic.kt) and [Phone.cpp](../ObserverAPK/app/src/main/cpp/Phone.cpp) |
| Terminal layout and navigation | [Prism](../ObserverC++/Prism/) and [Lens](../ObserverC++/Lens/) |
| Identity and saved profiles | [Inlay](./Inlay/) and [Invoke](./Inlay/Invoke/) |
| Receiving and forwarding packets | [Focus](./Shell/Focus/) and [Refract](./Shell/Refract/) |
| Field rules and transfers | [Horizon](./Core/Horizon/) and [Amber](./Core/Occlusions/Amber.cpp) |

<details>
<summary>Public Facets and private Scales</summary>

A **Facet** tells someone what to look for. Paste one into a Worm message or attach it to a Quark. The recipient can inspect it before choosing **Etch into Prism**.

| Public reference | What it identifies |
| :--- | :--- |
| `Mowsie:Name:Arc` | A Mowsie or Scribe |
| `Field:Name:Arc` | A Field |
| `Worm:Name:Arc` | A Worm, without access to its messages |

Use current builds on both devices and all relaying Scribes. Older Relics reject Quarks carrying a Worm Facet. On Android, sending a Quark or choosing a Scale recipient takes effect without a second confirmation. Local acceptance does not prove delivery.

</details>

---

[**`Apache 2.0`**](../../LICENSE)`∙`[**`Notice`**](../../NOTICE.md)
