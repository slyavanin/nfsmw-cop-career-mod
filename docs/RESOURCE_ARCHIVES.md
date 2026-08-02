# Custom resource archive lifecycle

`CLzcResourceLoader` is the single owner of custom archive scheduling. It
detours the verified `speed.exe` `CreateResourceFile` entrypoint at
`0x0065FD30` before the normal frontend boot phase and always delegates the
native archive first.

Each custom resource is described by one `SDescriptor` in
`ConfigureResources`:

- `path` is the game-relative archive name;
- `nativeParent` is the shipping archive whose lifecycle is the safe trigger;
- `format` selects preflight validation (`JDLZ` or raw texture bChunk);
- `inheritParentContext` copies the observed phase and memory class;
- `allowExplicitQueue` permits a fallback only when a known live phase exists;
- `prepare` and `ready` bracket native decompression and bChunk registration.

The state machine is `Idle -> Queueing -> Queued -> Ready`; atomic transitions
prevent duplicate insertion when the same parent is observed more than once.
A missing or malformed file is rejected before native allocation. A
phase-bound descriptor with no explicit safe point rejects late requests
instead of guessing phase numbers.

Current registry:

| Resource | Native trigger | Context | Late queue |
| --- | --- | --- | --- |
| `GLOBAL\\CopPlayerHUD.lzc` | `GLOBAL\\INGAMEB.LZC` | inherited | allowed gameplay fallback |
| `FRONTEND\\PoliceCareerIcon.bin` | `FRONTEND\\FRONTB.LZC` | fixed raw-TPK context | allowed frontend fallback |
| `FRONTEND\\CopPlayerFrontend.lzc` | `FRONTEND\\FRONTB.LZC` | inherited | forbidden |

`CopPlayerFrontend.lzc` contains `Police_Car_Select.fng`. Its prepare callback
temporarily aliases the stock `Car_Select.fng` controller factory; the ready
callback restores the factory after the game has constructed and registered
the new package. This gives the custom screen the native car-select controller
without modifying `FrontB.lzc` or keeping a global alias active.

To add another archive, define a descriptor and bind it to the shipping parent
that owns the same resource lifetime. Do not assign phase or memory values by
observation alone when a parent context can be inherited.
