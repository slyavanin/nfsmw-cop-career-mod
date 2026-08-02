# Native MainMenu item framework

`CMainMenuFramework` is the single owner of custom `MainMenu.fng` extension
hooks. It supports up to 16 declarative items while keeping `speed.exe` in
control of the carousel.

## Invariants

- Register every item before calling `Install`.
- Keep descriptor strings and callback contexts alive for the process lifetime.
- Create only one framework instance per process. Multiple features register
  with that instance instead of installing independent factory hooks.
- Call `PreparePackageSlots(package)` from the existing
  `FEPackage::Startup` hook before forwarding `MainMenu.fng` to the original
  method.
- Do not set icon position, size, alpha, visibility or animation time. The
  framework inserts all options before controller vtable slot `+0x40`
  finalizes the stock `IconScroller`.
- A resource scheduler may call `OnTextureResourceReady(textureHash)` after a
  custom TPK completes. The framework waits for native TPK publication and
  rebinds only the matching image.

## Registering an item

```cpp
CMainMenuFramework mainMenu;

bool OpenFeature(
    void* context,
    const CMainMenuFramework::SAction& action)
{
    auto* feature = static_cast<CMyFeature*>(context);
    return feature->Open(
        action.pOption,
        action.szPackageName,
        action.pObject,
        action.nParam1,
        action.nParam2);
}

void ObserveMainMenu(
    void* context,
    const CMainMenuFramework::SNotification& event)
{
    auto* feature = static_cast<CMyFeature*>(context);
    if (event.ePhase ==
            CMainMenuFramework::ENotifyPhase::AfterNative &&
        event.bThisItemSelected) {
        feature->FinishDeferredTransition();
    }
}

CMainMenuFramework::SItemDescriptor item{};
item.szId = "my_feature";              // unique stable diagnostic id
item.nIconHash = 0x12345678u;          // TPK BINKEY
item.nLanguageHash = 0x87654321u;      // stock caption fallback
item.nAuxiliaryHash = 0u;
item.nInsertAfterIconHash = stockIconHash; // optional ordering anchor
item.szSelectedLabel = gameEncodedText; // optional; nullptr uses language hash
item.pContext = &feature;
item.pActivate = &OpenFeature;
item.pNotify = &ObserveMainMenu;         // optional

CMainMenuFramework::TItemHandle handle;
if (!mainMenu.RegisterItem(item, &handle)) {
    // duplicate id, invalid descriptor, installed framework, or capacity
}
```

`nInsertAfterIconHash` is the BINKEY of an existing stock or custom icon. The
framework moves the new option immediately after that anchor before
`speed.exe` finalizes the native `IconScroller`. Zero preserves append order.
Several items using the same anchor retain registration order. Link order and
the corresponding native logical-slot coordinates move together; animation,
distance styles and clipping remain owned by the game.

`pActivate` can be reached first through `PAD_ACCEPT` and then through the
option's native `BUTTON_PRESSED`. A client that starts a deferred transition
should therefore make activation idempotent. Police Career does this with a
single pending-route flag.

`SNotification` is delivered for every MainMenu message in two phases:

- `BeforeNative` runs before the chained stock `UIMain::Notify`;
- `AfterNative` runs after stock notification and presentation refresh.

`bCustomItemSelected` identifies any framework item, while
`bThisItemSelected` identifies the descriptor receiving the callback.

## Installation and package startup

After all enabled features register their descriptors:

```cpp
mainMenu.Install(&LogMessage, &EnsureAllMainMenuResources);
```

The process-wide `FEPackage::Startup` hook performs the early reservation:

```cpp
if (IsMainMenuPackage(package) && mainMenu.IsInstalled()) {
    mainMenu.PreparePackageSlots(package);
}
return originalStartup(package, gameInterface);
```

For `N` registered items the framework clones `N` contiguous `option_N`
objects before Startup connects renderer resources. During `UIMain` build it
constructs the same number of native `IconOption` objects, binds them in
registration order and then returns control to the untouched controller
finalization pass.

## What the framework owns

- chaining the active `MainMenu.fng` factory;
- chaining the direct constructor call to `UIMain::BuildOptions`;
- insertion immediately before the final `GetFEngPackageLastButton` call;
- runtime `option_N` reservation and `IconOption` lifetime;
- shared option `React` dispatch;
- selected-label and texture rebinding;
- screen/controller callbacks that always forward to the previous vtables.

Clients own only feature state and navigation behavior. Police Career in
`police_career_menu.cpp` is the reference implementation.
