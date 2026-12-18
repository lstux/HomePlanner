# Architecture decisions

This document records decisions that should guide implementation. Decisions may be revised explicitly as the prototype teaches us more.

## ADR-001 — PWA first

**Status:** Accepted

The first user-facing application is a responsive PWA. It is the main administration and family interaction surface. Embedded displays and watches are additional clients, not separate products with independent business logic.

## ADR-002 — Local-first home central

**Status:** Accepted

A device in the home is the source of truth for shared household data. The initial central is a Waveshare ESP32-C6-LCD-1.47 with microSD; the target central is an ESP32-S3 touchscreen with microSD.

The central must remain useful without an external cloud service.

## ADR-003 — Optional remote storage

**Status:** Accepted

PocketBase is optional. It may be used later as a remote adapter, backup, or synchronization relay, but the application and logical data model must not require it.

The central storage abstraction must be independent from PocketBase-specific APIs or collection semantics.

## ADR-004 — Opportunistic synchronization

**Status:** Accepted

Clients keep durable local state and a durable outbox of local mutations. They synchronize when the central is reachable and continue offline otherwise.

The protocol must support:
- Stable operation identifiers.
- Idempotent retries.
- Acknowledgements.
- Incremental change retrieval.
- Explicit conflict detection/resolution.
- Private versus household-shared data boundaries.

Exact wire format and conflict policy remain to be designed.

## ADR-005 — SD storage and formatting

**Status:** Accepted

The central uses microSD for persistent shared data from the prototype onward.

Mounting failure must not trigger automatic formatting. Formatting, when supported, must be a deliberate administrative action with confirmation and clear warning that data will be destroyed.

## ADR-006 — OTA from the first firmware prototype

**Status:** Accepted

Firmware update capability is a first-version requirement, not a later enhancement.

The update design should include image validation, integrity verification, version reporting, failure-safe slot switching, and a tested recovery/rollback strategy. The existing sd-server implementation provides a starting point but does not yet provide automatic rollback after a new image boots.

## ADR-007 — Event-oriented domain model

**Status:** Proposed

Routine, calendar, shopping, and device changes should produce domain events. User interfaces and mascot reactions consume these events rather than embedding business rules in individual screens.

Event names and payload contracts remain to be defined.

## ADR-008 — Namespacing

**Status:** Accepted

In collection-based storage implementations, all Home collections use the **home_** prefix.

The product name shown in the UI is **Home**. The repository and software project are **HomePlanner**.

## ADR-009 — Mascots are a reusable presentation system

**Status:** Accepted

Mascot dialogue, context selection, personality, poses, and visual assets should be data-driven and separate from routine business logic. Existing character assets should be audited before creating new assets.

## ADR-010 — Remote access goes through an outbound relay, never an open port

**Status:** Accepted

A central never listens on the Internet (no port forwarding, no TLS server on the ESP32). It opens an outbound HTTPS long poll to a relay (`server/`, Go, behind nginx) that forwards a short allow-list of `/api/v1` requests from phones. Pairing, firmware update and peer admission stay local. Households have their own credentials on the relay (file or PocketBase); the relay address and credentials are set on the central and handed to the apps with the rest of the family configuration. Sharing between households (shared agenda, postcards) is store-and-forward data on the server, not tunnelling.

## ADR-011 — Household messaging

**Status:** Accepted (first version: firmware 0.32.0, app « Messages » tab)

Members of a household post short text messages to each other from the app; the central is the store, as for the rest of the household data, and messages go through the relay like any other request.

**Conversations** are derived from the family configuration, nobody creates them:

- `foyer`: every member, adults and children;
- `adultes`: validated adults only;
- `dm.<a>.<b>`: two members (ids sorted), for every pair, children included.

Free groups and conversations with other households (`ext.…`, cousins, grandparents) come later, with the link between households on the relay (ADR-010: store-and-forward on the server). The identifiers leave room for them.

**Messages** have an id chosen by the sending device (so a retry is never posted twice), a conversation, an author (the member of the device, set by the central, not trusted from the client), a time (the device's, refused if more than 5 minutes ahead of the central's clock) and a text (at most 1000 characters, no files in this first version). A message is never edited. Its author can delete it (from any of their devices); the deletion is kept as a short tombstone so that other devices drop it.

**Read receipts**: for each member and conversation the central keeps the last message read (one small record, updated by the member's devices). The app shows unread counts and « Lu par … » under the last messages.

**Retention**: 30 days. The central drops older messages and their tombstones; the apps do the same with their local copy.

**Storage and API**: messages are not entities of the sync core. The core keeps every entity in RAM (`SyncCore::entities_`), and a month of messages would not fit in a central without PSRAM. They go to an append-only file on the storage (SD card, or the FAT partition of the T5), with a small index in RAM, compacted when old messages expire. Their own endpoints, added to the relay allow-list:

- `GET /api/v1/messages?since=<seq>`: messages, deletions and read receipts after a sequence number, only for the conversations the device's member is part of, in pages;
- `POST /api/v1/messages`: post (idempotent by message id);
- `POST /api/v1/messages/delete`: delete one's own message;
- `POST /api/v1/messages/read`: move one's read pointer.

**Rights**, checked by the central on every call: the device must be identified as a member and validated (adult or child); `adultes` is reserved to adults; a `dm` only to its two members; children can write everywhere they can read. Messages are stored in clear on the central (not end-to-end encrypted): anyone holding the card can read them.

**Not in the first version**: notifications that wake the phone (Web Push needs a push service: the relay could send them later), conversations between households, pictures, centrals' screens (a later step: unread count and last message, more room on the T5). On the Waveshare C6 the first version overflowed its firmware slot by 10 KB; the large font (21 KB, only used for a few titles there) was dropped to make room. A board without room can still be built without messaging (`HP_HAS_MESSAGES 0`, routes answer 501).
