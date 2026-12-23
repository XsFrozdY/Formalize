Everything in Structure has a level:

- **UI**: a complete interface. Holds Windows and Widgets.
- **Window**: something that opens and closes, such as the bags.
- **Widget**: one frame in the game, such as the player frame. Its **frame type** says which.
- **Component**: one shape, bar, text or button.
- **Effect**: something that happens to a Component.
- **Support**: a helper for an effect, such as the shape of a particle.

You can skip levels: a Widget can stand on its own without a UI.

**Stack** decides what lies on top. A higher number is nearer to you.
