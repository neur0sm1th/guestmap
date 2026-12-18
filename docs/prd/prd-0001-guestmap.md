# PRD-0001 Guestmap

Dec 18, 2026 · @Matt Mutz

## Summary

Guestmap is a one-page public microsite at guestmap.matt365.net, served from an ESP32 microcontroller, where visitors drop a pin on a world map to say “I was here.” Each drop snaps to the nearest named place, such as a city or town, and grows that place’s circle, so the map becomes a proportional symbol map of where visitors come from, viewable as recent or all time. The site suggests the visitor’s approximate location as a starting point, and the visitor decides where the pin goes.

The project revives a past Netduino web server in modern form. It doubles as a TypeScript refresher, and its public face is the novelty of being served from a $5 chip in Oshkosh.

## Goals and non-goals

**Goals**

- Give visitors a quick, playful way to leave a mark, and a reason to come back and see who else did.
- Run a real public site on a microcontroller, at no monthly hosting cost.
- Refresh TypeScript on the front end and rebuild HTTP-from-sockets skills on the device.
- Keep it small enough to finish and run without ongoing effort.

**Non-goals**

- Accounts, profiles, or any way to identify visitors.
- Analytics or tracking beyond counting drops.
- Free-text messages in v1.
- High availability. Downtime during a power or internet outage is acceptable.

## Visitor experience

1. The visitor opens the page and sees a world map of circles, each sized by how many visitors dropped there.
2. The map centers on a suggested spot near the visitor’s approximate location, with a draggable pin.
3. The visitor moves the pin anywhere, or leaves it where it is, and presses Drop pin.
4. Their drop snaps to the nearest named place and grows that circle, and they can switch between Recent and All time.

If no location can be suggested, the map opens on a world view. A short line on the page explains what is and isn’t saved.

## Principles

- **The visitor chooses.** The suggested location is only a starting point. Nothing is stored unless the visitor drops a pin.
- **Coarse by design.** Drops are counted per named place, so no single visit or home can be picked out.
- **Anonymous.** No accounts, cookies, or tracking, consistent with the 99 Credits stance.
- **Free.** No ads, purchases, or tip jars.
- **Small.** Everything the site knows lives on the chip. Its limits are part of its character.

## v1 scope

**In**

- One public page with a map, suggested location, draggable pin, and Drop pin.
- Circles sized by visit count per named place, with Recent (last 30 days) and All time views. Nearby places merge into one circle as the map zooms out, so Chicago and Cicero are one circle from afar and two up close.
- Per-place counts and a place list (gazetteer) stored on the ESP32.
- Served through the home network’s Cloudflare Tunnel, with Cloudflare caching in front.
- Basic abuse protection: rate limits per visitor.
- A short “served from a microcontroller” note on the page.

**Later**

- Messages with drops, via a pick-list or moderated text.
- Live chip vitals (uptime, memory, requests served).
- Write-ups of how it was built.

## Success measures

- The site stays up for 30 days unattended, apart from home outages.
- Drops arrive from people other than the owner.
- Some visitors return to see how the map has changed.
- The device survives a burst of traffic, such as a shared link, without falling over.

## Risks and open questions

**Risks**

- **Abuse:** repeated drops inflating one circle. Mitigated by rate limits; a way to correct counts may be needed.
- **Load:** the ESP32 handles few connections at once. Mitigated by Cloudflare caching.
- **Wrong suggestions:** IP-based locations can be off by a city or more, especially for VPN users. The visitor can correct it.
- **Storage limits:** small, because storage grows with the number of places visited, not the number of visits.

**Open questions**

- Place list: which gazetteer, and what minimum population makes a place count on its own (it decides whether Cicero is separate from Chicago, and whether Oshkosh stays separate from its neighbors)?
- How should circle size scale so large cities don’t swamp the map while single visits stay visible?
- Is there a way to correct an inflated circle, and who does it?
