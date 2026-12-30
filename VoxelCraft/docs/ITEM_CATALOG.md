# Vanilla item registry data

Target: Minecraft Java Edition 26.4.1.

The generated catalogue contains all 1,686 item registry identifiers in the versioned dataset. It includes the exact English display name and translation key, default maximum stack size, maximum durability where applicable, rarity, item category, and feature flags.

Data provenance:
- Item and block registry snapshots: https://github.com/gr1zDEV/MCData
- Default item components: https://github.com/misode/mcmeta/tree/26.4.1-summary/item_components
- English language resource: https://github.com/misode/mcmeta/tree/26.4.1-assets-tiny/assets/minecraft/lang

Block-item flags are based on intersection with the 26.4.1 block registry. Flags for food, consumables, tools, weapons, equipment, spawn eggs, and potions are derived from the versioned default item components.

This is registry metadata, not complete gameplay parity. Food effects, crafting, equipment attributes, durability use, projectiles, item use, block placement, and other behaviours still require separate systems. Numeric IDs are deterministic for this generated dataset but must not be used as long-term save identifiers; persist the namespaced identifier so registry ordering can change safely between versions.
