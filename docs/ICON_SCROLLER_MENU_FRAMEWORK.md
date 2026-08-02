# Native IconScroller menu variants

`CIconScrollerMenuFramework` creates declarative variants of an existing
frontend icon-scroller screen without replacing its FNG or reimplementing its
controller.

The framework wraps the package's registered screen factory. The original
factory still:

1. allocates the exact stock screen class;
2. constructs and binds every stock `IconOption`;
3. finalizes the native linked list and controller;
4. restores the package's remembered selection.

If a registered variant's `pIsActive` predicate succeeds, the framework then
matches stock options by texture BINKEY and applies the descriptor fields. A
descriptor can replace icon/label/auxiliary hashes, supply selected text,
observe or consume activation, change the title and refresh dynamic package
data. All zero or null fields retain their stock values.

```cpp
const CIconScrollerMenuFramework::SItemDescriptor items[] = {
    {
        "continue",
        0x12BB5EA2u, // stock option identity
        0u,          // retain stock icon
        0u,          // retain stock language hash
        0u,
        "Continue duty",
        context,
        &ActivateContinue,
    },
};

CIconScrollerMenuFramework::SMenuDescriptor menu{};
menu.szId = "my_variant";
menu.szPackageName = "MainMenu_Sub.fng";
menu.pContext = context;
menu.pIsActive = &IsMyVariantActive;
menu.pPresent = &PresentMyStatistics;
menu.szTitle = "my menu";
menu.nTitleObjectHash1 = 0x03C458C1u;
menu.nTitleObjectHash2 = 0xB5C74226u;
menu.pItems = items;
menu.nItemCount = 1u;

framework.RegisterMenu(menu);
framework.Install(&LogMessage);
```

`pActivate` returns `true` only when it completely owns the action. Returning
`false` delegates the message to the exact `React` method captured from the
matched stock option. This makes it possible to preserve native save/profile
flows while adding feature-specific intent around them.

All variants registered in one framework instance target the same package.
The first active predicate wins. Descriptors and item records are copied into
fixed process-lifetime storage; feature code does not need to keep temporary
descriptor arrays alive.

## Ownership boundary

The framework owns only copied descriptors and small replacement vtables. It
does not own the screen, option, package or render objects. Native deleting
destructors remain in both wrapped vtables. Native refresh runs before custom
presentation, so the stock controller remains authoritative for selection,
position, scale, colour, alpha and animation timing.
