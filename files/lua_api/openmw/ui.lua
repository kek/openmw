---
-- Controls user interface.
-- @context menu|player
-- @module ui
-- @usage
-- local ui = require('openmw.ui')

--- Cursor capture modes.
-- @type CursorMode
-- @field CONFINED The cursor can move only within the OpenMW window. It interacts with UI widgets, does not rotate the camera, and does not trigger gameplay mouse bindings.
-- @field FREE The cursor can move outside the OpenMW window. It interacts with UI widgets, does not rotate the camera, and does not trigger gameplay mouse bindings.
-- @field LOCKED The cursor uses relative mouse input, rotates the camera, and does not interact with UI widgets.

--- Cursor capture modes.
-- @field [parent=#ui] #CursorMode CursorMode

--- Set how the mouse pointer is captured and whether it interacts with UI widgets. Cursor visibility is controlled separately.
-- @function [parent=#ui] setCursorMode
-- @param #CursorMode mode

--- Get the current mouse pointer capture mode.
-- @function [parent=#ui] getCursorMode
-- @return #CursorMode

--- Set the cursor position in pixels. The position is clamped to the OpenMW window.
-- @function [parent=#ui] setCursorPosition
-- @param openmw.util#Vector2 position

--- Return the cursor position in pixels.
-- @function [parent=#ui] getCursorPosition
-- @return openmw.util#Vector2

--- Set whether the mouse cursor is visible.
-- @function [parent=#ui] setCursorVisible
-- @param #boolean visible

--- Return whether the mouse cursor is visible.
-- @function [parent=#ui] getCursorVisible
-- @return #boolean

--- Override the engine cursor. Pass `nil` to restore the cursor back to engine-controlled.
-- @function [parent=#ui] setCursor
-- @param #CursorResource cursor

--- Return the currently displayed Lua cursor resource in this Lua context, including MENU cursors in PLAYER scripts, or `nil` when a native cursor or a PLAYER cursor in MENU scripts is displayed.
-- @function [parent=#ui] getCursor
-- @return #CursorResource cursor

---
-- Widget types
-- @field [parent=#ui] #TYPE TYPE

---
-- Alignment values (details depend on the specific property). For horizontal alignment the order is left to right, for vertical alignment the order is top to bottom.
-- @type ALIGNMENT
-- @field Start
-- @field Center
-- @field End

---
-- Alignment values (left to right, top to bottom)
-- @field [parent=#ui] #ALIGNMENT ALIGNMENT

---
-- Tools for working with layers
-- @field [parent=#ui] #Layers layers

---
-- All available widget types
-- @type TYPE
-- @field Widget Base widget type
-- @field Text Display text
-- @field TextEdit Accepts user text input
-- @field Window Can be moved and resized by the user
-- @field Image Displays an image
-- @field Flex Aligns widgets in a row or column
-- @field Container Automatically wraps around its contents

---
-- Shows given message at the bottom of the screen.
-- @function [parent=#ui] showMessage
-- @param #string msg
-- @param #table options An optional table with additional optional arguments. Can contain:
--
--   * `showInDialogue` - If true, this message will only be shown in the dialogue window. If false, it will always be shown in a message box.
--                        When omitted, the message will be displayed in the dialogue window if it is open and will be shown at the bottom of the screen otherwise.
-- @usage local params = {
--    showInDialogue=false
-- };
-- ui.showMessage("Hello world", params)

---
-- Predefined colors for console output
-- @field [parent=#ui] #CONSOLE_COLOR CONSOLE_COLOR

---
-- Predefined colors for console output
-- @type CONSOLE_COLOR
-- @field openmw.util#Color Default
-- @field openmw.util#Color Error
-- @field openmw.util#Color Success
-- @field openmw.util#Color Info

---
-- Print to the in-game console.
-- @function [parent=#ui] printToConsole
-- @param #string msg
-- @param openmw.util#Color color

---
-- Set mode of the in-game console.
-- The mode can be any string, by default is empty.
-- If not empty, then the console doesn't handle mwscript commands and
-- instead passes user input to Lua scripts via `onConsoleCommand` engine handler.
-- @function [parent=#ui] setConsoleMode
-- @param #string mode

---
-- Set selected object for console.
-- @function [parent=#ui] setConsoleSelectedObject
-- @param openmw.core#GameObject obj

---
-- Returns the size of the OpenMW window in pixels as a 2D vector.
-- @function [parent=#ui] screenSize
-- @return openmw.util#Vector2

---
-- Converts a given table of tables into an @{openmw.ui#Content}
-- @function [parent=#ui] content
-- @param #table table
-- @return #Content

---
-- Creates a UI element from the given layout table
-- @function [parent=#ui] create
-- @param #Layout layout
-- @param #table options Optional table, can take the following options:
--
--   * `noWarnUnused` - if set to true this element will never generate warnings about unused properties.
--
-- @return #Element

---
-- Returns currently rendered Lua UI root Elements in this Lua context.
-- If `layer` is provided, only Elements attached to that layer are returned.
-- Elements in distinct MyGUI layer nodes are returned from lower to higher render order. Elements sharing a layer
-- node, such as those on a non-overlapped layer, retain an unspecified relative order.
-- All Lua-created layers do not share a single layer node, and thus individual elements in a Lua-created
-- layer are returned in their rendering order bottom-to-top.
-- Note: this returns Elements created with `ui.create`. It does not return native engine UI widgets or child layouts
-- that are not separate Elements.
-- @function [parent=#ui] getElements
-- @param #string layer Optional layer name
-- @return #list<#Element>

---
-- Adds a settings page to main menu setting's Scripts tab.
-- @function [parent=#ui] registerSettingsPage
-- @param #SettingsPageOptions page

---
-- Removes the settings page
-- @function [parent=#ui] removeSettingsPage
-- @param #SettingsPageOptions page must be the exact same table of options as the one passed to registerSettingsPage

---
-- Table with settings page options, passed as an argument to ui.registerSettingsPage
-- @type SettingsPageOptions
-- @field #string name Name of the page, displayed in the list, used for search
-- @field #string searchHints Additional keywords used in search, not displayed anywhere
-- @field #Element element The page's UI, which will be attached to the settings tab. The root widget has to have a fixed size. Set the `size` field in `props`, `relativeSize` is ignored.

---
-- Update all existing UI elements. Potentially extremely slow, so only call this when necessary, e. g. after overriding a template.
-- @function [parent=#ui] updateAll

---
-- Layout
-- @type Layout
-- @field type Type of the widget, one of the values in #TYPE. Must match the type in #Template if both are present
-- @field #string layer Optional layout to display in. Only applies for the root widget.
--   Note: if the #Element isn't attached to anything, it won't be visible!
-- @field #string name Optional name of the layout. Allows access by name from Content
-- @field #table props Optional table of widget properties
-- @field #table events Optional table of event callbacks
-- @field #Content content Optional @{openmw.ui#Content} of children layouts
-- @field #Template template Optional #Template
-- @field #table external Optional table of external properties
-- @field userData Arbitrary data for you to use, e. g. when receiving the layout in an event callback

---
-- Template
-- @type Template
-- @field #table props
-- @field #Content content
-- @field type One of the values in #TYPE, serves as the default value for the #Layout

---
-- @type Layer
-- @field #string name Name of the layer
-- @field openmw.util#Vector2 size Size of the layer in pixels

---
-- Layers. Implements [iterables#List](iterables.html#List) of #Layer.
-- @type Layers
-- @list <#Layer>
-- @usage
-- ui.layers.insertAfter('HUD', 'NewLayer', { interactive = true })
-- local fourthLayer = ui.layers[4]
-- local windowsIndex = ui.layers.indexOf('Windows')
-- for i, layer in ipairs(ui.layers) do
--   print('layer', i, layer.name, layer.size)
-- end

---
-- Index of the layer with the given name. Returns nil if the layer doesn't exist
-- @function [parent=#Layers] indexOf
-- @param #string name Name of the layer
-- @return #number, #nil index

---
-- Creates a layer and inserts it after another layer (shifts indexes of some other layers).
-- @function [parent=#Layers] insertAfter
-- @param #string afterName Name of the layer after which the new layer will be inserted
-- @param #string name Name of the new layer
-- @param #table options Table with a boolean `interactive` field (default is true). Layers with interactive = false will ignore all mouse interactions.

---
-- Creates a layer and inserts it before another layer (shifts indexes of some other layers).
-- @function [parent=#Layers] insertBefore
-- @param #string beforeName Name of the layer before which the new layer will be inserted
-- @param #string name Name of the new layer
-- @param #table options Table with a boolean `interactive` field (default is true). Layers with interactive = false will ignore all mouse interactions.

---
-- Content. An array-like container, which allows to reference elements by their name.
-- Implements [iterables#List](iterables.html#List) of #Layout or #Element and [iterables#Map](iterables.html#Map) of #string to #Layout or #Element.
-- @type Content
-- @list <#any>
-- @usage
-- local content = ui.content {
--    { name = 'input' },
-- }
-- -- bad idea!
-- -- content[1].name = 'otherInput'
-- -- do this instead:
-- content.input = { name = 'otherInput' }
-- @usage
-- local content = ui.content {
--    { name = 'display' },
--    { name = 'submit' },
-- }
-- -- allowed, but shifts all the items after it "up" the array
-- content.display = nil
-- -- still no holes after this!
-- @usage
-- -- iterate over a Content
-- for i = 1, #content do
--    print('widget',content[i].name,'at',i)
-- end
-- @usage
-- -- Note: layout names can collide with method names. Because of that you can't use a layout name such as "insert":
-- local content = ui.content {
--     { name = 'insert '}
-- }
-- content.insert.content = ui.content {} -- fails here, content.insert is a function!

---
-- Content also acts as a map of names to Layouts
-- @function [parent=#Content] __index
-- @param self
-- @param #string name
-- @return #any

---
-- Puts the layout at given index by shifting all the elements after it
-- @function [parent=#Content] insert
-- @param self
-- @param #number index
-- @param #any layoutOrElement

---
-- Adds the layout at the end of the Content
-- (same as calling insert with `last index + 1`)
-- @function [parent=#Content] add
-- @param self
-- @param #any layoutOrElement

---
-- Finds the index of the given layout. If it is not in the container, returns nil
-- @function [parent=#Content] indexOf
-- @param self
-- @param #any layoutOrElement
-- @return #number, #nil index

---
-- Element. An element of the user interface
-- @type Element

---
-- Refreshes the rendered element to match the current layout state.
-- Refreshes positions and sizes, but not the layout of the child Elements.
-- @function [parent=#Element] update
-- @param self

-- @usage
-- local child = ui.create {
--     type = ui.TYPE.Text,
--     props = {
--         text = 'child 1',
--     },
-- }
-- local parent = ui.create {
--     content = ui.content {
--         child,
--         {
--             type = ui.TYPE.Text,
--             props = {
--                 text = 'parent 1',
--             },
--         }
--     }
-- }
-- -- ...
-- child.layout.props.text = 'child 2'
-- parent.layout.content[2].props.text = 'parent 2'
-- parent:update() -- will show 'parent 2', but 'child 1'


---
-- Destroys the element
-- @function [parent=#Element] destroy
-- @param self

---
-- Access or replace the element's layout
--   Note: Is reset to `nil` on `destroy`
-- @field [parent=#Element] #Layout layout

---
-- Mouse event, passed as an argument to relevant UI events
-- @type MouseEvent
-- @field openmw.util#Vector2 position Absolute position of the mouse cursor
-- @field openmw.util#Vector2 offset Position of the mouse cursor relative to the widget
-- @field #number button Mouse button which triggered the event.
--   Matches the arguments of @{openmw_input#input.isMouseButtonPressed} (`nil` for none, 1 for left, 3 for right).

---
-- Mouse wheel event, passed as an argument to mouseWheel UI events
-- @type MouseWheelEvent
-- @field openmw.util#Vector2 position Absolute position of the mouse cursor
-- @field openmw.util#Vector2 delta The wheel delta on the X and Y axis. The values are usually -1, 0 or 1, but may be different for high-precision wheels such as fraction values.

---
-- Register a new texture resource. Can be used to manually atlas UI textures.
-- @function [parent=#ui] texture
-- @param #TextureResourceOptions options
-- @return #TextureResource
-- @usage
-- local ui = require('openmw.ui')
-- local vector2 = require('openmw.util').vector2
-- local myAtlas = 'textures/my_atlas.dds' -- a 128x128 atlas
-- local texture1 = ui.texture { -- texture in the top left corner of the atlas
--     path = myAtlas,
--     offset = vector2(0, 0),
--     size = vector2(64, 64),
-- }
-- local texture2 = ui.texture { -- texture in the top right corner of the atlas
--     path = myAtlas,
--     offset = vector2(64, 0),
--     size = vector2(64, 64),
-- }

---
-- A texture ready to be used by UI widgets
-- @type TextureResource
-- @field #string path Path to the texture file
-- @field openmw.util#Vector2 offset Offset of this resource in the texture. (0, 0) by default
-- @field openmw.util#Vector2 size Size of the resource in the texture. (0, 0) by default. 0 means the whole texture size is used.

---
-- Table with arguments passed to ui.texture.
-- @type TextureResourceOptions
-- @field #string path Path to the texture file. Required
-- @field openmw.util#Vector2 offset Offset of this resource in the texture. (0, 0) by default
-- @field openmw.util#Vector2 size Size of the resource in the texture. (0, 0) by default. 0 means the whole texture size is used.

---
-- Register a hardware cursor backed by a texture in the virtual filesystem. Use the result as a widget's `props.cursor`, or pass it to @{#(ui).setCursor} to override all widget cursors.
-- Registering the same name again replaces the cursor in the current Lua context (MENU or PLAYER), including for existing widgets and overrides.
-- Cursor resources compare equal when their names and Lua contexts match.
-- MENU cursors are also available to PLAYER layouts by name, unless overridden by a PLAYER registration.
-- MENU cursors persist when starting a new game or loading a saved game; PLAYER cursors are cleared.
-- A full Lua reload clears both contexts and reruns the MENU scripts to register their cursors again.
-- OpenMW registers `arrow`, `hresize`, `vresize`, `dresize`, `dresize2`, and `drop_ground` in the MENU context.
-- A widget's string `props.pointer` can refer to a registered cursor by name, with MENU registrations as a fallback in PLAYER layouts.
-- @function [parent=#ui] cursor
-- @param #CursorResourceOptions options
-- @return #CursorResource
-- @usage
-- local ui = require('openmw.ui')
-- local vector2 = require('openmw.util').vector2
-- local hand = ui.cursor {
--     name = 'my_mod_hand',
--     path = 'textures/my_mod/hand.dds',
--     size = vector2(32, 32),
--     hotspot = vector2(2, 1),
--     rotation = math.pi / 2,
-- }
-- local button = ui.create {
--     type = ui.TYPE.Widget,
--     props = { cursor = hand },
-- }

--- A hardware cursor ready to be used by Lua UI widgets.
-- @type CursorResource
-- @field #string name Registered name of the cursor (read-only)
-- @field #string path Path to the texture file
-- @field openmw.util#Vector2 size Cursor size in pixels
-- @field openmw.util#Vector2 hotspot Position in pixels within the cursor texture that tracks the mouse pointer
-- @field #number rotation Clockwise rotation in radians, normalized to [0, 2π)

--- Table with arguments passed to ui.cursor.
-- @type CursorResourceOptions
-- @field #string name Name to register in the current Lua context. Optional; a unique name is generated when omitted or empty
-- @field #string path Path to the cursor texture file. Required
-- @field openmw.util#Vector2 size Size of the cursor in pixels, at most 128 by 128. Required
-- @field openmw.util#Vector2 hotspot Position in pixels within the cursor texture that tracks the mouse pointer. Required
-- @field #number rotation Optional clockwise rotation in radians (0 by default). The hotspot is specified in the final rotated cursor canvas - rotation does not enlarge that canvas.

---
-- The conversation in the dialogue window, as the player sees it.
-- @type Dialogue
-- @field openmw.core#GameObject actor The actor the player is talking to.
-- @field #list<#string> topics Topics the player can ask about, in the order the window lists them.
-- @field #list<#string> services Services the actor offers, such as `Barter` or `Travel` (localized names, as listed above the topics).
-- @field #list<#DialogueChoice> choices Answers to the current question. While it is not empty, topics can not be selected.
-- @field #boolean isOver True if the conversation has ended and only goodbye is possible.
-- @field #number historySize Number of entries in the conversation history.

---
-- An answer to a question in the dialogue window.
-- @type DialogueChoice
-- @field #string text The answer as shown.
-- @field #number id Pass to @{#ui.selectDialogueChoice}.

---
-- An entry in the conversation history.
-- @type DialogueHistoryEntry
-- @field #string title The topic or service the entry answers; empty for greetings and messages.
-- @field #string text The text shown, with variables such as the player's name filled in.

---
-- The open conversation, or nil if the dialogue window is closed. Only for player scripts.
-- @function [parent=#ui] getDialogue
-- @return #Dialogue
-- @usage local dialogue = ui.getDialogue()
-- if dialogue then print(dialogue.actor, #dialogue.topics) end

---
-- Entries of the conversation history, from the given index (1 by default) to the newest.
-- Only for player scripts. Raises an error if no conversation is open.
-- @function [parent=#ui] getDialogueHistory
-- @param #number first Index of the first entry to return (optional)
-- @return #list<#DialogueHistoryEntry>
-- @usage local before = ui.getDialogue().historySize
-- ui.selectDialogueTopic('latest rumors')
-- -- in a later frame:
-- for _, entry in ipairs(ui.getDialogueHistory(before + 1)) do print(entry.title, entry.text) end

---
-- Ask about a topic, or open a service, as if the player clicked it in the dialogue window.
-- Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if no conversation is open, if the topic or service is not available, if a question is waiting
-- for an answer, or if the conversation is over.
-- @function [parent=#ui] selectDialogueTopic
-- @param #string topic A topic or service name, exactly as in @{#Dialogue}.topics or @{#Dialogue}.services

---
-- Answer the current question in the dialogue window, as if the player clicked the answer.
-- Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if no conversation is open or the choice is not available.
-- @function [parent=#ui] selectDialogueChoice
-- @param #number id @{#DialogueChoice}.id

---
-- End the conversation, as if the player clicked Goodbye. Does nothing while a question is waiting for an answer.
-- Takes effect at the end of the frame. Only for player scripts. Raises an error if no conversation is open.
-- @function [parent=#ui] endDialogue

---
-- An open service window: travel, training, spells or repair.
-- @type Service
-- @field #string window The window, as in @{#ui.WINDOW}: `Travel`, `Training`, `SpellBuying` or `MerchantRepair`.
-- @field openmw.core#GameObject actor The actor offering the service.
-- @field #list<#ServiceOffer> offers Offers in the order the window lists them.

---
-- An offer in a service window.
-- @type ServiceOffer
-- @field #string id Pass to @{#ui.selectServiceOffer}: the destination name, skill id, spell id, or the id of the item to repair.
-- @field #string name The destination, skill, spell or item as shown.
-- @field #number price Price in gold.
-- @field #boolean available False if selecting it would be refused, for lack of gold, or for training because the
-- trainer is not better at the skill or the skill has reached its governing attribute.
-- @field openmw.core#GameObject item The item to repair; nil for other services.

---
-- The open service window, or nil. Only for player scripts.
-- @function [parent=#ui] getService
-- @return #Service

---
-- Select an offer in the open service window, as if the player clicked it: travel, train, buy the spell or repair the
-- item, paying for it. Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if no service window is open, or the offer is unknown or not available.
-- @function [parent=#ui] selectServiceOffer
-- @param #string id @{#ServiceOffer}.id

---
-- The open barter window.
-- @type Barter
-- @field openmw.core#GameObject actor The merchant.
-- @field #number merchantGold Gold the merchant has to trade with.
-- @field #number balance Gold the merchant pays the player if the deal is accepted; negative if the player pays.
-- After a refused haggle it stays at the haggled amount, as in the window.
-- @field #number merchantOffer The balance at the merchant's prices, before haggling.
-- @field #list<#BarterItem> merchantItems Items the merchant sells, not counting those in the deal.
-- @field #list<#BarterItem> playerItems Items the player can sell to the merchant, not counting those in the deal. Equipped items are left out.
-- @field #list<#BarterItem> buying Items the player is buying in the deal.
-- @field #list<#BarterItem> selling Items the player is selling in the deal.

---
-- An item stack in the barter window.
-- @type BarterItem
-- @field openmw.core#GameObject item
-- @field #number count
-- @field #number price Price of one item, as the merchant offers it now.

---
-- The open barter window, or nil. Only for player scripts.
-- @function [parent=#ui] getBarter
-- @return #Barter

---
-- Add items to the deal, as if the player clicked them: buy a merchant's item, or sell one of the player's.
-- Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if the barter window is not open, or the merchant neither sells nor buys the item.
-- @function [parent=#ui] addToBarter
-- @param openmw.core#GameObject item From @{#Barter}.merchantItems or @{#Barter}.playerItems
-- @param #number count How many (1 by default; at most the stack)

---
-- Take items back out of the deal. Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if the barter window is not open or the item is not in the deal.
-- @function [parent=#ui] removeFromBarter
-- @param openmw.core#GameObject item From @{#Barter}.buying or @{#Barter}.selling
-- @param #number count How many (1 by default)

---
-- Offer the deal, as if the player clicked Offer. If accepted, items and gold change hands and the barter window
-- closes; if not, it stays open. Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if the barter window is not open.
-- @function [parent=#ui] offerBarter
-- @param #number balance Optional haggled balance, as @{#Barter}.balance: ask for more gold, or offer to pay less.
-- The merchant may refuse it.

---
-- The open container window: a chest, a corpse, or a pickpocket victim.
-- @type Container
-- @field openmw.core#GameObject container
-- @field #list<#ContainerItem> items Item stacks as the window shows them; when pickpocketing, only those the player noticed.

---
-- An item stack in a container.
-- @type ContainerItem
-- @field openmw.core#GameObject item
-- @field #number count

---
-- The open container window, or nil. Only for player scripts.
-- @function [parent=#ui] getContainer
-- @return #Container

---
-- Take items from the open container, as if the player clicked them: taking owned items is a crime if seen, and
-- pickpocketing can fail. Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if the container window is not open or the item is not in it.
-- @function [parent=#ui] takeFromContainer
-- @param openmw.core#GameObject item From @{#Container}.items
-- @param #number count How many (1 by default; at most the stack)

---
-- Take everything from the open container and close it, as if the player clicked Take All.
-- Takes effect at the end of the frame. Only for player scripts. Raises an error if the container window is not open.
-- @function [parent=#ui] takeAllFromContainer

---
-- Put one of the player's items in the open container. Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if the container window is not open, or the item is not in the player's inventory or is equipped.
-- @function [parent=#ui] putInContainer
-- @param openmw.core#GameObject item
-- @param #number count How many (1 by default; at most the stack)

---
-- The open book or scroll.
-- @type OpenBook
-- @field openmw.core#GameObject item
-- @field #boolean canTake Whether the window has a Take button; false if the player already has the item

---
-- The open book or scroll, or nil. Only for player scripts.
-- @function [parent=#ui] getBook
-- @return #OpenBook

---
-- Take the open book or scroll and close it, as if the player clicked Take: taking owned items is a crime if seen.
-- Takes effect at the end of the frame. Only for player scripts.
-- Raises an error if no book or scroll is open, or it can not be taken.
-- @function [parent=#ui] takeBook

---
-- The rest window, if open: the player opens it with `I.UI.addMode('Rest')`, as the rest key does. Only for player scripts.
-- @function [parent=#ui] getRest
-- @return #RestWindow or nil

---
-- @type RestWindow
-- @field #boolean canSleep Whether the player may sleep here; otherwise resting only waits
-- @field #boolean isWaiting Whether time is passing now
-- @field #number hoursToHeal Hours of rest until health and magicka are full

---
-- Rest or wait, as the rest window's buttons do; it starts on the next frame. Only for player scripts.
-- Raises an error if the rest window is not open or time is already passing.
-- @function [parent=#ui] rest
-- @param #number hours 1 to 24, or 0 to rest until healed

---
-- The level up window, if open. Only for player scripts.
-- @function [parent=#ui] getLevelUp
-- @return #LevelUpWindow or nil

---
-- @type LevelUpWindow
-- @field #number count How many attributes to choose
-- @field #list<#LevelUpAttribute> attributes

---
-- @type LevelUpAttribute
-- @field #string id
-- @field #number base The attribute's base value
-- @field #number multiplier How much choosing it raises it

---
-- Raise these attributes and level up, as choosing them and pressing OK does. Takes effect at the end of the frame.
-- Only for player scripts. Raises an error if the level up window is not open, or the attributes are not `count`
-- distinct attribute ids.
-- @function [parent=#ui] levelUp
-- @param #list<#string> attributes

---
-- Persuade the actor in the open dialogue, as the persuasion window does; the response goes to the dialogue history.
-- Takes effect at the end of the frame. Only for player scripts. Raises an error if there is no dialogue, the actor
-- can not be persuaded, a question waits for an answer, or the player lacks the gold for a bribe.
-- @function [parent=#ui] persuade
-- @param #string kind admire, intimidate, taunt, bribe10, bribe100 or bribe1000

---
-- The latest messages shown to the player (at most 50, oldest first), including those shown in the dialogue window
-- and questions. Only for player scripts.
-- @function [parent=#ui] getMessages
-- @return #Messages

---
-- @type Messages
-- @field #number total How many messages were shown since the game started
-- @field #list<#string> messages

---
-- The message box waiting for the player to press a button, if any. Only for player scripts.
-- @function [parent=#ui] getInteractiveMessage
-- @return #InteractiveMessage or nil

---
-- @type InteractiveMessage
-- @field #string text
-- @field #list<#string> buttons

---
-- Press a button of the waiting message box, as clicking it does. Takes effect at the end of the frame. Only for
-- player scripts. Raises an error if no message box waits, or there is no such button.
-- @function [parent=#ui] pressMessageButton
-- @param #number index The button's index in `buttons`

---
-- The alchemy window, if open. Only for player scripts.
-- @function [parent=#ui] getAlchemy
-- @return #AlchemyWindow or nil

---
-- @type AlchemyWindow
-- @field #list<openmw.core#GameObject> ingredients The chosen ingredients
-- @field #list<openmw.core#GameObject> apparatus The apparatus in use
-- @field #list<#AlchemyEffect> effects What the potion would do
-- @field #string name The potion's name
-- @field #number maxCount How many potions the ingredients make at most

---
-- @type AlchemyEffect
-- @field #string id The magic effect's id
-- @field #string affected The affected skill or attribute, if any

---
-- Add an ingredient from the player's inventory, as clicking it does. Takes effect at the end of the frame. Only for
-- player scripts.
-- @function [parent=#ui] addAlchemyIngredient
-- @param openmw.core#GameObject item

---
-- Take out the ingredient in a slot. Takes effect at the end of the frame. Only for player scripts.
-- @function [parent=#ui] removeAlchemyIngredient
-- @param #number index 1 to 4

---
-- Brew potions, as Create does; the result is shown as a message. Takes effect at the end of the frame. Only for
-- player scripts.
-- @function [parent=#ui] brewPotions
-- @param #string name The potion's name, or empty to keep the suggested one
-- @param #number count How many (1 by default; at most `maxCount`)

---
-- The spellmaking window, if open. Only for player scripts.
-- @function [parent=#ui] getSpellmaking
-- @return #SpellmakingWindow or nil

---
-- @type SpellmakingWindow
-- @field openmw.core#GameObject actor The spellmaker
-- @field #string name
-- @field #list<#string> knownEffects Ids of the magic effects the player may use
-- @field #list<#MagicEffectParams> effects The chosen effects
-- @field #number magickaCost
-- @field #number price
-- @field #number successChance

---
-- @type MagicEffectParams
-- @field #string id The magic effect's id
-- @field #string affectedSkill For effects on a skill
-- @field #string affectedAttribute For effects on an attribute
-- @field #string range self, touch or target
-- @field #number area
-- @field #number duration
-- @field #number magnitudeMin
-- @field #number magnitudeMax

---
-- Buy the designed spell, as Buy does; problems are shown as messages. Takes effect at the end of the frame. Only
-- for player scripts.
-- @function [parent=#ui] buySpell
-- @param #string name The spell's name

---
-- The enchanting window, if open. Only for player scripts.
-- @function [parent=#ui] getEnchanting
-- @return #EnchantingWindow or nil

---
-- @type EnchantingWindow
-- @field openmw.core#GameObject enchanter The enchanter, or nil when the player enchants
-- @field openmw.core#GameObject item The item to enchant, if chosen
-- @field openmw.core#GameObject soulGem The soul gem, if chosen
-- @field #string name
-- @field #string type castOnce, castOnStrike, castOnUse or constantEffect
-- @field #list<#string> knownEffects Ids of the magic effects the player may use
-- @field #list<#MagicEffectParams> effects The chosen effects
-- @field #number points The enchantment points the effects take
-- @field #number maxPoints The enchantment points the item holds
-- @field #number castCost
-- @field #number charge The soul gem's charge
-- @field #number successChance
-- @field #number price

---
-- Choose the item to enchant, from the player's inventory. Takes effect at the end of the frame. Only for player
-- scripts.
-- @function [parent=#ui] chooseEnchantingItem
-- @param openmw.core#GameObject item

---
-- Choose a filled soul gem from the player's inventory. Takes effect at the end of the frame. Only for player scripts.
-- @function [parent=#ui] chooseSoulGem
-- @param openmw.core#GameObject item

---
-- Switch to the next kind of enchantment the item allows, as the type button does. Takes effect at the end of the
-- frame. Only for player scripts.
-- @function [parent=#ui] nextEnchantmentType

---
-- Enchant, as Buy or Create does; problems are shown as messages. Takes effect at the end of the frame. Only for
-- player scripts.
-- @function [parent=#ui] enchant
-- @param #string name The new item's name, or empty to keep it

---
-- Add a magic effect in the open spellmaking or enchanting window, as the effect editor does; the numbers are kept
-- within the editor's limits. Takes effect at the end of the frame. Only for player scripts. Raises an error saying
-- why, if the effect can not be added.
-- @function [parent=#ui] addMagicEffect
-- @param #MagicEffectParams effect range is self by default, magnitudes and duration 1, area 0

---
-- Remove a chosen magic effect in the open spellmaking or enchanting window. Takes effect at the end of the frame.
-- Only for player scripts.
-- @function [parent=#ui] removeMagicEffect
-- @param #number index The effect's index in `effects`

return nil
