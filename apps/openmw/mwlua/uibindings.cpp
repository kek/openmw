#include "uibindings.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

#include <components/lua/util.hpp>
#include <components/lua_ui/alignment.hpp>
#include <components/lua_ui/content.hpp>
#include <components/lua_ui/element.hpp>
#include <components/lua_ui/layers.hpp>
#include <components/lua_ui/registerscriptsettings.hpp>
#include <components/lua_ui/resources.hpp>
#include <components/lua_ui/util.hpp>

#include <components/misc/convert.hpp>
#include <components/misc/finitevalues.hpp>
#include <components/misc/strings/format.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>
#include <components/vfs/manager.hpp>

#include <cmath>
#include <numbers>

#include "context.hpp"
#include "luamanagerimp.hpp"
#include "object.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"
#include "../mwgui/alchemywindow.hpp"
#include "../mwgui/bookwindow.hpp"
#include "../mwgui/container.hpp"
#include "../mwgui/dialogue.hpp"
#include "../mwgui/enchantingdialog.hpp"
#include "../mwgui/inventorywindow.hpp"
#include "../mwgui/levelupdialog.hpp"
#include "../mwgui/messagebox.hpp"
#include "../mwgui/mode.hpp"
#include "../mwgui/scrollwindow.hpp"
#include "../mwgui/serviceoffers.hpp"
#include "../mwgui/spellcreationdialog.hpp"
#include "../mwgui/tradewindow.hpp"
#include "../mwgui/waitdialog.hpp"
#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/inventorystore.hpp"
#include "../mwworld/worldmodel.hpp"

#include <format>

namespace sol
{
    template <>
    struct is_automagical<LuaUi::Layer> : std::false_type
    {
    };
}

namespace MWLua
{
    namespace
    {
        constexpr int sMaxCursorSize = 128;

        const std::unordered_map<MWGui::GuiMode, std::string_view> modeToName{
            { MWGui::GM_Inventory, "Interface" },
            { MWGui::GM_Container, "Container" },
            { MWGui::GM_Companion, "Companion" },
            { MWGui::GM_MainMenu, "MainMenu" },
            { MWGui::GM_Journal, "Journal" },
            { MWGui::GM_Scroll, "Scroll" },
            { MWGui::GM_Book, "Book" },
            { MWGui::GM_Alchemy, "Alchemy" },
            { MWGui::GM_Repair, "Repair" },
            { MWGui::GM_Dialogue, "Dialogue" },
            { MWGui::GM_Barter, "Barter" },
            { MWGui::GM_Rest, "Rest" },
            { MWGui::GM_SpellBuying, "SpellBuying" },
            { MWGui::GM_Travel, "Travel" },
            { MWGui::GM_SpellCreation, "SpellCreation" },
            { MWGui::GM_Enchanting, "Enchanting" },
            { MWGui::GM_Recharge, "Recharge" },
            { MWGui::GM_Training, "Training" },
            { MWGui::GM_MerchantRepair, "MerchantRepair" },
            { MWGui::GM_Levelup, "LevelUp" },
            { MWGui::GM_Name, "ChargenName" },
            { MWGui::GM_Race, "ChargenRace" },
            { MWGui::GM_Birth, "ChargenBirth" },
            { MWGui::GM_Class, "ChargenClass" },
            { MWGui::GM_ClassGenerate, "ChargenClassGenerate" },
            { MWGui::GM_ClassPick, "ChargenClassPick" },
            { MWGui::GM_ClassCreate, "ChargenClassCreate" },
            { MWGui::GM_Review, "ChargenClassReview" },
            { MWGui::GM_Loading, "Loading" },
            { MWGui::GM_LoadingWallpaper, "LoadingWallpaper" },
            { MWGui::GM_Jail, "Jail" },
            { MWGui::GM_QuickKeysMenu, "QuickKeysMenu" },
        };

        bool isAllowedWithoutGame(MWGui::GuiMode mode)
        {
            return mode == MWGui::GM_MainMenu || mode == MWGui::GM_Loading || mode == MWGui::GM_LoadingWallpaper;
        }

        const auto nameToMode = [] {
            std::unordered_map<std::string_view, MWGui::GuiMode> res;
            for (const auto& [mode, name] : modeToName)
                res[name] = mode;
            return res;
        }();
    }

    namespace
    {
        MWGui::DialogueWindow* getDialogueWindow()
        {
            MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();
            if (!windowManager->containsMode(MWGui::GM_Dialogue))
                return nullptr;
            for (MWGui::WindowBase* window : windowManager->getGuiModeWindows(MWGui::GM_Dialogue))
            {
                auto* dialogue = dynamic_cast<MWGui::DialogueWindow*>(window);
                if (dialogue != nullptr && !dialogue->getActor().isEmpty())
                    return dialogue;
            }
            return nullptr;
        }

        MWGui::DialogueWindow& requireDialogueWindow()
        {
            MWGui::DialogueWindow* dialogue = getDialogueWindow();
            if (dialogue == nullptr)
                throw std::runtime_error("No conversation is open");
            return *dialogue;
        }

        // Selections run on the main thread later, when the conversation may already be over.
        void addDialogueAction(
            LuaManager* luaManager, std::function<void(MWGui::DialogueWindow&)> fn, std::string_view name)
        {
            luaManager->addAction(
                [fn = std::move(fn)] {
                    if (MWGui::DialogueWindow* dialogue = getDialogueWindow())
                        fn(*dialogue);
                },
                name);
        }

        MWGui::ServiceOffers* getServiceWindow()
        {
            MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();
            for (MWGui::GuiMode mode :
                { MWGui::GM_Travel, MWGui::GM_Training, MWGui::GM_SpellBuying, MWGui::GM_MerchantRepair })
            {
                if (!windowManager->containsMode(mode))
                    continue;
                for (MWGui::WindowBase* window : windowManager->getGuiModeWindows(mode))
                {
                    auto* service = dynamic_cast<MWGui::ServiceOffers*>(window);
                    if (service != nullptr && !service->getServiceActor().isEmpty())
                        return service;
                }
            }
            return nullptr;
        }

        MWGui::TradeWindow* getBarterWindow()
        {
            MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();
            if (!windowManager->containsMode(MWGui::GM_Barter))
                return nullptr;
            for (MWGui::WindowBase* window : windowManager->getGuiModeWindows(MWGui::GM_Barter))
            {
                auto* trade = dynamic_cast<MWGui::TradeWindow*>(window);
                if (trade != nullptr && !trade->getActor().isEmpty())
                    return trade;
            }
            return nullptr;
        }

        MWGui::TradeWindow& requireBarterWindow()
        {
            MWGui::TradeWindow* trade = getBarterWindow();
            if (trade == nullptr)
                throw std::runtime_error("The barter window is not open");
            return *trade;
        }

        LObject itemObject(const MWWorld::Ptr& item)
        {
            MWBase::Environment::get().getWorldModel()->registerPtr(item);
            return LObject(item);
        }

        sol::table barterItems(sol::state_view& lua, const std::vector<MWGui::TradeWindow::BarterItem>& items)
        {
            sol::table result(lua, sol::create);
            for (const MWGui::TradeWindow::BarterItem& item : items)
            {
                sol::table entry(lua, sol::create);
                entry["item"] = itemObject(item.mItem);
                entry["count"] = item.mCount;
                entry["price"] = item.mPrice;
                result.add(LuaUtil::makeReadOnly(entry));
            }
            return LuaUtil::makeReadOnly(result);
        }

        void addServiceApi(sol::table& api, const Context& context)
        {
            api["getService"] = [](sol::this_state thisState) -> sol::object {
                const MWGui::ServiceOffers* service = getServiceWindow();
                if (service == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["window"] = std::string(dynamic_cast<const MWGui::WindowBase*>(service)->getWindowIdForLua());
                result["actor"] = LObject(service->getServiceActor());
                sol::table offers(lua, sol::create);
                for (const MWGui::ServiceOffer& offer : service->getOffers())
                {
                    sol::table entry(lua, sol::create);
                    entry["id"] = offer.mId;
                    entry["name"] = offer.mName;
                    entry["price"] = offer.mPrice;
                    entry["available"] = offer.mAvailable;
                    if (!offer.mItem.isEmpty())
                        entry["item"] = itemObject(offer.mItem);
                    offers.add(LuaUtil::makeReadOnly(entry));
                }
                result["offers"] = LuaUtil::makeReadOnly(offers);
                return LuaUtil::makeReadOnly(result);
            };
            api["selectServiceOffer"] = [luaManager = context.mLuaManager](std::string_view id) {
                const MWGui::ServiceOffers* service = getServiceWindow();
                if (service == nullptr)
                    throw std::runtime_error("No service window is open");
                const auto offers = service->getOffers();
                auto found = std::find_if(
                    offers.begin(), offers.end(), [id](const MWGui::ServiceOffer& offer) { return offer.mId == id; });
                if (found == offers.end())
                    throw std::runtime_error(std::format("'{}' is not offered", id));
                if (!found->mAvailable)
                    throw std::runtime_error(std::format("'{}' is not available, for lack of gold or skill", id));
                luaManager->addAction(
                    [id = std::string(id)] {
                        if (MWGui::ServiceOffers* window = getServiceWindow())
                            window->selectOffer(id);
                    },
                    "Select service offer");
            };

            api["getBarter"] = [](sol::this_state thisState) -> sol::object {
                const MWGui::TradeWindow* trade = getBarterWindow();
                if (trade == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["actor"] = LObject(trade->getActor());
                result["merchantGold"] = trade->getMerchantGold();
                result["balance"] = trade->getBalance();
                result["merchantOffer"] = trade->getMerchantOffer();
                result["merchantItems"] = barterItems(lua, trade->getMerchantItems());
                result["playerItems"] = barterItems(lua, trade->getPlayerItems());
                result["buying"] = barterItems(lua, trade->getBuying());
                result["selling"] = barterItems(lua, trade->getSelling());
                return LuaUtil::makeReadOnly(result);
            };
            auto changeDeal
                = [luaManager = context.mLuaManager](const LObject& item, sol::optional<size_t> count, bool add) {
                      const size_t n = count.value_or(1);
                      if (n == 0)
                          throw std::runtime_error("count must be positive");
                      luaManager->addAction(
                          [item, n, add] {
                              MWGui::TradeWindow* window = getBarterWindow();
                              const MWWorld::Ptr& ptr = item.ptrOrEmpty();
                              if (window == nullptr || ptr.isEmpty())
                                  return;
                              if (add)
                                  window->addToDeal(ptr, n);
                              else
                                  window->removeFromDeal(ptr, n);
                          },
                          add ? "Add to barter" : "Remove from barter");
                  };
            api["addToBarter"] = [changeDeal](const LObject& item, sol::optional<size_t> count) {
                const MWGui::TradeWindow& trade = requireBarterWindow();
                const MWWorld::Ptr ptr = item.ptr();
                const auto merchant = trade.getMerchantItems();
                const auto player = trade.getPlayerItems();
                const auto isItem = [&](const MWGui::TradeWindow::BarterItem& x) { return x.mItem == ptr; };
                if (std::none_of(merchant.begin(), merchant.end(), isItem)
                    && std::none_of(player.begin(), player.end(), isItem))
                    throw std::runtime_error("The merchant neither sells nor buys this item");
                changeDeal(item, count, true);
            };
            api["removeFromBarter"] = [changeDeal](const LObject& item, sol::optional<size_t> count) {
                const MWGui::TradeWindow& trade = requireBarterWindow();
                const MWWorld::Ptr ptr = item.ptr();
                const auto buying = trade.getBuying();
                const auto selling = trade.getSelling();
                const auto isItem = [&](const MWGui::TradeWindow::BarterItem& x) { return x.mItem == ptr; };
                if (std::none_of(buying.begin(), buying.end(), isItem)
                    && std::none_of(selling.begin(), selling.end(), isItem))
                    throw std::runtime_error("This item is not in the deal");
                changeDeal(item, count, false);
            };
            api["offerBarter"] = [luaManager = context.mLuaManager](sol::optional<int> balance) {
                requireBarterWindow();
                luaManager->addAction(
                    [balance = balance ? std::optional<int>(*balance) : std::nullopt] {
                        if (MWGui::TradeWindow* window = getBarterWindow())
                            window->offerDeal(balance);
                    },
                    "Offer barter");
            };
        }

        MWGui::ContainerWindow* getContainerWindow()
        {
            MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();
            if (!windowManager->containsMode(MWGui::GM_Container))
                return nullptr;
            for (MWGui::WindowBase* window : windowManager->getGuiModeWindows(MWGui::GM_Container))
            {
                auto* container = dynamic_cast<MWGui::ContainerWindow*>(window);
                if (container != nullptr && !container->getContainer().isEmpty())
                    return container;
            }
            return nullptr;
        }

        MWGui::ContainerWindow& requireContainerWindow()
        {
            MWGui::ContainerWindow* container = getContainerWindow();
            if (container == nullptr)
                throw std::runtime_error("The container window is not open");
            return *container;
        }

        void addContainerApi(sol::table& api, const Context& context)
        {
            api["getContainer"] = [](sol::this_state thisState) -> sol::object {
                const MWGui::ContainerWindow* window = getContainerWindow();
                if (window == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["container"] = LObject(window->getContainer());
                sol::table items(lua, sol::create);
                for (const MWGui::ItemStack& stack : window->getItems())
                {
                    sol::table entry(lua, sol::create);
                    entry["item"] = itemObject(stack.mBase);
                    entry["count"] = stack.mCount;
                    items.add(LuaUtil::makeReadOnly(entry));
                }
                result["items"] = LuaUtil::makeReadOnly(items);
                return LuaUtil::makeReadOnly(result);
            };
            api["takeFromContainer"] = [luaManager = context.mLuaManager](
                                           const LObject& item, sol::optional<size_t> count) {
                const auto items = requireContainerWindow().getItems();
                const MWWorld::Ptr ptr = item.ptr();
                if (std::none_of(items.begin(), items.end(), [&](const MWGui::ItemStack& x) { return x.mBase == ptr; }))
                    throw std::runtime_error("This item is not in the container");
                const size_t n = count.value_or(1);
                luaManager->addAction(
                    [item, n] {
                        MWGui::ContainerWindow* window = getContainerWindow();
                        if (window != nullptr && !item.ptrOrEmpty().isEmpty())
                            window->takeItem(item.ptrOrEmpty(), n);
                    },
                    "Take from container");
            };
            api["takeAllFromContainer"] = [luaManager = context.mLuaManager]() {
                requireContainerWindow();
                luaManager->addAction(
                    [] {
                        if (MWGui::ContainerWindow* window = getContainerWindow())
                            window->takeAll();
                    },
                    "Take all from container");
            };
            api["putInContainer"]
                = [luaManager = context.mLuaManager](const LObject& item, sol::optional<size_t> count) {
                      requireContainerWindow();
                      const MWWorld::Ptr ptr = item.ptr();
                      const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
                      if (ptr.getContainerStore() != &player.getClass().getContainerStore(player))
                          throw std::runtime_error("This item is not in the player's inventory");
                      if (player.getClass().getInventoryStore(player).isEquipped(ptr))
                          throw std::runtime_error("This item is equipped; unequip it first");
                      const size_t n = count.value_or(1);
                      luaManager->addAction(
                          [item, n] {
                              MWGui::ContainerWindow* window = getContainerWindow();
                              if (window != nullptr && !item.ptrOrEmpty().isEmpty())
                                  window->putItem(item.ptrOrEmpty(), n);
                          },
                          "Put in container");
                  };
        }

        template <class T>
        T* getModeWindow(MWGui::GuiMode mode)
        {
            MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();
            if (!windowManager->containsMode(mode))
                return nullptr;
            for (MWGui::WindowBase* window : windowManager->getGuiModeWindows(mode))
                if (auto* found = dynamic_cast<T*>(window))
                    return found;
            return nullptr;
        }

        template <class T>
        T& requireModeWindow(MWGui::GuiMode mode, std::string_view what)
        {
            T* window = getModeWindow<T>(mode);
            if (window == nullptr)
                throw std::runtime_error(std::format("The {} window is not open", what));
            return *window;
        }

        template <class T>
        void addModeWindowAction(
            LuaManager* luaManager, MWGui::GuiMode mode, std::function<void(T&)> fn, std::string_view name)
        {
            luaManager->addAction(
                [mode, fn = std::move(fn)] {
                    if (T* window = getModeWindow<T>(mode))
                        fn(*window);
                },
                name);
        }

        void addBookApi(sol::table& api, const Context& context)
        {
            api["getBook"] = [](sol::this_state thisState) -> sol::object {
                MWWorld::Ptr ptr;
                bool canTake = false;
                if (const auto* book = getModeWindow<MWGui::BookWindow>(MWGui::GM_Book))
                {
                    ptr = book->getBook();
                    canTake = book->canTake();
                }
                else if (const auto* scroll = getModeWindow<MWGui::ScrollWindow>(MWGui::GM_Scroll))
                {
                    ptr = scroll->getScroll();
                    canTake = scroll->canTake();
                }
                if (ptr.isEmpty())
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["item"] = itemObject(ptr);
                result["canTake"] = canTake;
                return LuaUtil::makeReadOnly(result);
            };
            api["takeBook"] = [luaManager = context.mLuaManager]() {
                const auto* book = getModeWindow<MWGui::BookWindow>(MWGui::GM_Book);
                const auto* scroll = getModeWindow<MWGui::ScrollWindow>(MWGui::GM_Scroll);
                if (book == nullptr && scroll == nullptr)
                    throw std::runtime_error("No book or scroll is open");
                if (!(book != nullptr ? book->canTake() : scroll->canTake()))
                    throw std::runtime_error("The open book or scroll can not be taken");
                if (book != nullptr)
                    addModeWindowAction<MWGui::BookWindow>(
                        luaManager, MWGui::GM_Book, [](MWGui::BookWindow& window) { window.take(); }, "Take book");
                else
                    addModeWindowAction<MWGui::ScrollWindow>(
                        luaManager, MWGui::GM_Scroll, [](MWGui::ScrollWindow& window) { window.take(); },
                        "Take scroll");
            };
        }

        MWWorld::Ptr requirePlayerItem(const LObject& item)
        {
            MWWorld::Ptr ptr = item.ptr();
            MWWorld::Ptr player = MWMechanics::getPlayer();
            if (ptr.getContainerStore() != &player.getClass().getContainerStore(player))
                throw std::runtime_error("The item is not in the player's inventory");
            return ptr;
        }

        std::string_view rangeName(int range)
        {
            switch (range)
            {
                case ESM::RT_Self:
                    return "self";
                case ESM::RT_Touch:
                    return "touch";
                default:
                    return "target";
            }
        }

        sol::table effectParams(sol::state_view& lua, const std::vector<ESM::ENAMstruct>& effects)
        {
            sol::table result(lua, sol::create);
            for (const ESM::ENAMstruct& effect : effects)
            {
                sol::table entry(lua, sol::create);
                entry["id"] = effect.mEffectID.serializeText();
                if (!effect.mSkill.empty())
                    entry["affectedSkill"] = effect.mSkill.serializeText();
                if (!effect.mAttribute.empty())
                    entry["affectedAttribute"] = effect.mAttribute.serializeText();
                entry["range"] = rangeName(effect.mRange);
                entry["area"] = effect.mArea;
                entry["duration"] = effect.mDuration;
                entry["magnitudeMin"] = effect.mMagnMin;
                entry["magnitudeMax"] = effect.mMagnMax;
                result.add(LuaUtil::makeReadOnly(entry));
            }
            return LuaUtil::makeReadOnly(result);
        }

        sol::table knownEffects(sol::state_view& lua, const MWGui::EffectEditorBase& editor)
        {
            sol::table result(lua, sol::create);
            for (const ESM::MagicEffect* effect : editor.getKnownEffects())
                result.add(effect->mId.serializeText());
            return LuaUtil::makeReadOnly(result);
        }

        MWGui::EffectEditorBase* getEffectEditor()
        {
            if (auto* spellmaking = getModeWindow<MWGui::SpellCreationDialog>(MWGui::GM_SpellCreation))
                return spellmaking;
            if (auto* enchanting = getModeWindow<MWGui::EnchantingDialog>(MWGui::GM_Enchanting))
                return enchanting;
            return nullptr;
        }

        ESM::ENAMstruct effectFromTable(const sol::table& params)
        {
            ESM::ENAMstruct effect;
            effect.mEffectID = ESM::RefId::deserializeText(params.get<std::string_view>("id"));
            if (auto skill = params.get<sol::optional<std::string_view>>("affectedSkill"))
                effect.mSkill = ESM::RefId::deserializeText(*skill);
            if (auto attribute = params.get<sol::optional<std::string_view>>("affectedAttribute"))
                effect.mAttribute = ESM::RefId::deserializeText(*attribute);
            std::string_view range = params.get_or<std::string_view>("range", "self");
            if (range == "self")
                effect.mRange = ESM::RT_Self;
            else if (range == "touch")
                effect.mRange = ESM::RT_Touch;
            else if (range == "target")
                effect.mRange = ESM::RT_Target;
            else
                throw std::runtime_error("range must be self, touch or target");
            effect.mArea = params.get_or("area", 0);
            effect.mDuration = params.get_or("duration", 1);
            effect.mMagnMin = params.get_or("magnitudeMin", 1);
            effect.mMagnMax = params.get_or("magnitudeMax", effect.mMagnMin);
            return effect;
        }

        void addRestApi(sol::table& api, const Context& context)
        {
            api["getRest"] = [](sol::this_state thisState) -> sol::object {
                const auto* wait = getModeWindow<MWGui::WaitDialog>(MWGui::GM_Rest);
                if (wait == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["canSleep"] = wait->getCanSleep();
                result["isWaiting"] = wait->isWaiting();
                result["hoursToHeal"] = MWBase::Environment::get().getMechanicsManager()->getHoursToRest();
                return LuaUtil::makeReadOnly(result);
            };
            api["rest"] = [luaManager = context.mLuaManager](int hours) {
                const auto& wait = requireModeWindow<MWGui::WaitDialog>(MWGui::GM_Rest, "rest");
                if (wait.isWaiting())
                    throw std::runtime_error("Already resting");
                addModeWindowAction<MWGui::WaitDialog>(
                    luaManager, MWGui::GM_Rest, [hours](MWGui::WaitDialog& window) { window.rest(hours); }, "Rest");
            };

            api["getLevelUp"] = [](sol::this_state thisState) -> sol::object {
                const auto* levelUp = getModeWindow<MWGui::LevelupDialog>(MWGui::GM_Levelup);
                if (levelUp == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                MWWorld::Ptr player = MWMechanics::getPlayer();
                const MWMechanics::NpcStats& stats = player.getClass().getNpcStats(player);
                sol::table result(lua, sol::create);
                result["count"] = levelUp->getCoinCount();
                sol::table attributes(lua, sol::create);
                for (const ESM::Attribute& attribute : MWBase::Environment::get().getESMStore()->get<ESM::Attribute>())
                {
                    sol::table entry(lua, sol::create);
                    entry["id"] = attribute.mId.serializeText();
                    entry["base"] = stats.getAttribute(attribute.mId).getBase();
                    entry["multiplier"] = stats.getLevelupAttributeMultiplier(attribute.mId);
                    attributes.add(LuaUtil::makeReadOnly(entry));
                }
                result["attributes"] = LuaUtil::makeReadOnly(attributes);
                return LuaUtil::makeReadOnly(result);
            };
            api["levelUp"] = [luaManager = context.mLuaManager](const sol::table& ids) {
                const auto& levelUp = requireModeWindow<MWGui::LevelupDialog>(MWGui::GM_Levelup, "level up");
                std::vector<ESM::RefId> attributes;
                const auto& store = MWBase::Environment::get().getESMStore()->get<ESM::Attribute>();
                for (size_t i = 1; i <= ids.size(); ++i)
                {
                    ESM::RefId id = ESM::RefId::deserializeText(ids.get<std::string_view>(i));
                    if (store.search(id) == nullptr)
                        throw std::runtime_error(std::format("No attribute {}", id.toDebugString()));
                    if (std::find(attributes.begin(), attributes.end(), id) != attributes.end())
                        throw std::runtime_error("Each attribute can be chosen once");
                    attributes.push_back(id);
                }
                if (attributes.size() != levelUp.getCoinCount())
                    throw std::runtime_error(std::format("Choose {} attributes", levelUp.getCoinCount()));
                addModeWindowAction<MWGui::LevelupDialog>(
                    luaManager, MWGui::GM_Levelup,
                    [attributes = std::move(attributes)](MWGui::LevelupDialog& window) { window.levelUp(attributes); },
                    "Level up");
            };

            api["persuade"] = [luaManager = context.mLuaManager](std::string_view kind) {
                static const std::unordered_map<std::string_view,
                    std::pair<MWBase::MechanicsManager::PersuasionType, int>>
                    kinds{
                        { "admire", { MWBase::MechanicsManager::PT_Admire, 0 } },
                        { "intimidate", { MWBase::MechanicsManager::PT_Intimidate, 0 } },
                        { "taunt", { MWBase::MechanicsManager::PT_Taunt, 0 } },
                        { "bribe10", { MWBase::MechanicsManager::PT_Bribe10, 10 } },
                        { "bribe100", { MWBase::MechanicsManager::PT_Bribe100, 100 } },
                        { "bribe1000", { MWBase::MechanicsManager::PT_Bribe1000, 1000 } },
                    };
                auto found = kinds.find(kind);
                if (found == kinds.end())
                    throw std::runtime_error("Persuasion is admire, intimidate, taunt, bribe10, bribe100 or bribe1000");
                const MWGui::DialogueWindow& dialogue = requireDialogueWindow();
                const std::string persuasion = MWBase::Environment::get()
                                                   .getESMStore()
                                                   ->get<ESM::GameSetting>()
                                                   .find("sPersuasion")
                                                   ->mValue.getString();
                const std::vector<std::string> services = dialogue.getServices();
                if (std::find(services.begin(), services.end(), persuasion) == services.end())
                    throw std::runtime_error("This actor can not be persuaded");
                if (!dialogue.getChoices().empty())
                    throw std::runtime_error("Answer the question first, with selectDialogueChoice");
                MWWorld::Ptr player = MWMechanics::getPlayer();
                if (player.getClass().getContainerStore(player).count(MWWorld::ContainerStore::sGoldId)
                    < found->second.second)
                    throw std::runtime_error("Not enough gold");
                addDialogueAction(
                    luaManager,
                    [type = found->second.first](
                        MWGui::DialogueWindow& window) { window.getPersuasionDialog().persuade(type); },
                    "Persuade");
            };

            api["getMessages"] = [](sol::this_state thisState) {
                sol::state_view lua(thisState);
                MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();
                sol::table result(lua, sol::create);
                result["total"] = windowManager->getMessageCount();
                sol::table messages(lua, sol::create);
                for (const std::string& message : windowManager->getRecentMessages())
                    messages.add(message);
                result["messages"] = LuaUtil::makeReadOnly(messages);
                return LuaUtil::makeReadOnly(result);
            };
            api["getInteractiveMessage"] = [](sol::this_state thisState) -> sol::object {
                const MWGui::InteractiveMessageBox* box
                    = MWBase::Environment::get().getWindowManager()->getInteractiveMessageBox();
                if (box == nullptr || box->mMarkedToDelete)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["text"] = box->getMessage();
                sol::table buttons(lua, sol::create);
                for (const std::string& button : box->getButtons())
                    buttons.add(button);
                result["buttons"] = LuaUtil::makeReadOnly(buttons);
                return LuaUtil::makeReadOnly(result);
            };
            api["pressMessageButton"] = [luaManager = context.mLuaManager](size_t index) {
                const MWGui::InteractiveMessageBox* box
                    = MWBase::Environment::get().getWindowManager()->getInteractiveMessageBox();
                if (box == nullptr || box->mMarkedToDelete)
                    throw std::runtime_error("No message is waiting for an answer");
                if (index < 1 || index > box->getButtons().size())
                    throw std::runtime_error("No such button");
                luaManager->addAction(
                    [index] {
                        MWBase::Environment::get().getWindowManager()->pressInteractiveMessageButton(index - 1);
                    },
                    "Press message button");
            };
        }

        void addCraftingApi(sol::table& api, const Context& context)
        {
            api["getAlchemy"] = [](sol::this_state thisState) -> sol::object {
                const auto* window = getModeWindow<MWGui::AlchemyWindow>(MWGui::GM_Alchemy);
                if (window == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                const MWMechanics::Alchemy& alchemy = window->getAlchemy();
                sol::table result(lua, sol::create);
                sol::table ingredients(lua, sol::create);
                for (auto it = alchemy.beginIngredients(); it != alchemy.endIngredients(); ++it)
                    if (!it->isEmpty())
                        ingredients.add(itemObject(*it));
                result["ingredients"] = LuaUtil::makeReadOnly(ingredients);
                sol::table apparatus(lua, sol::create);
                for (auto it = alchemy.beginTools(); it != alchemy.endTools(); ++it)
                    if (!it->isEmpty())
                        apparatus.add(itemObject(*it));
                result["apparatus"] = LuaUtil::makeReadOnly(apparatus);
                sol::table effects(lua, sol::create);
                for (const MWMechanics::EffectKey& key : alchemy.listEffects())
                {
                    sol::table entry(lua, sol::create);
                    entry["id"] = key.mId.serializeText();
                    if (!key.mArg.empty())
                        entry["affected"] = key.mArg.serializeText();
                    effects.add(LuaUtil::makeReadOnly(entry));
                }
                result["effects"] = LuaUtil::makeReadOnly(effects);
                result["name"] = window->getPotionName();
                result["maxCount"] = alchemy.countPotionsToBrew();
                return LuaUtil::makeReadOnly(result);
            };
            api["addAlchemyIngredient"] = [luaManager = context.mLuaManager](const LObject& item) {
                requireModeWindow<MWGui::AlchemyWindow>(MWGui::GM_Alchemy, "alchemy");
                MWWorld::Ptr ptr = requirePlayerItem(item);
                if (ptr.getType() != ESM::Ingredient::sRecordId)
                    throw std::runtime_error("That is not an ingredient");
                addModeWindowAction<MWGui::AlchemyWindow>(
                    luaManager, MWGui::GM_Alchemy,
                    [item](MWGui::AlchemyWindow& window) {
                        MWWorld::Ptr ptr = item.ptrOrEmpty();
                        if (!ptr.isEmpty())
                            window.addIngredient(ptr);
                    },
                    "Add alchemy ingredient");
            };
            api["removeAlchemyIngredient"] = [luaManager = context.mLuaManager](size_t index) {
                requireModeWindow<MWGui::AlchemyWindow>(MWGui::GM_Alchemy, "alchemy");
                if (index < 1 || index > 4)
                    throw std::runtime_error("There are 4 ingredient slots");
                addModeWindowAction<MWGui::AlchemyWindow>(
                    luaManager, MWGui::GM_Alchemy,
                    [index](MWGui::AlchemyWindow& window) { window.removeIngredient(index - 1); },
                    "Remove alchemy ingredient");
            };
            api["brewPotions"] = [luaManager = context.mLuaManager](std::string_view name, sol::optional<int> count) {
                requireModeWindow<MWGui::AlchemyWindow>(MWGui::GM_Alchemy, "alchemy");
                addModeWindowAction<MWGui::AlchemyWindow>(
                    luaManager, MWGui::GM_Alchemy,
                    [name = std::string(name), count = count.value_or(1)](
                        MWGui::AlchemyWindow& window) { window.brew(name, count); },
                    "Brew potions");
            };

            api["getSpellmaking"] = [](sol::this_state thisState) -> sol::object {
                const auto* window = getModeWindow<MWGui::SpellCreationDialog>(MWGui::GM_SpellCreation);
                if (window == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["actor"] = LObject(window->getActor());
                result["name"] = window->getName();
                result["knownEffects"] = knownEffects(lua, *window);
                result["effects"] = effectParams(lua, window->getEffects());
                result["magickaCost"] = window->getMagickaCost();
                result["price"] = window->getPrice();
                result["successChance"] = window->getSuccessChance();
                return LuaUtil::makeReadOnly(result);
            };
            api["buySpell"] = [luaManager = context.mLuaManager](std::string_view name) {
                requireModeWindow<MWGui::SpellCreationDialog>(MWGui::GM_SpellCreation, "spellmaking");
                addModeWindowAction<MWGui::SpellCreationDialog>(
                    luaManager, MWGui::GM_SpellCreation,
                    [name = std::string(name)](MWGui::SpellCreationDialog& window) {
                        window.setName(name);
                        window.buy();
                    },
                    "Buy spell");
            };

            api["getEnchanting"] = [](sol::this_state thisState) -> sol::object {
                const auto* window = getModeWindow<MWGui::EnchantingDialog>(MWGui::GM_Enchanting);
                if (window == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                const MWMechanics::Enchanting& enchanting = window->getEnchanting();
                sol::table result(lua, sol::create);
                MWWorld::Ptr enchanter = window->getEnchanter();
                if (!enchanter.isEmpty() && enchanter != MWMechanics::getPlayer() && enchanter.getClass().isActor())
                    result["enchanter"] = LObject(enchanter);
                if (!enchanting.getOldItem().isEmpty())
                    result["item"] = itemObject(enchanting.getOldItem());
                if (!enchanting.getGem().isEmpty())
                    result["soulGem"] = itemObject(enchanting.getGem());
                result["name"] = window->getName();
                switch (enchanting.getCastStyle())
                {
                    case ESM::Enchantment::CastOnce:
                        result["type"] = "castOnce";
                        break;
                    case ESM::Enchantment::WhenStrikes:
                        result["type"] = "castOnStrike";
                        break;
                    case ESM::Enchantment::WhenUsed:
                        result["type"] = "castOnUse";
                        break;
                    case ESM::Enchantment::ConstantEffect:
                        result["type"] = "constantEffect";
                        break;
                }
                result["knownEffects"] = knownEffects(lua, *window);
                result["effects"] = effectParams(lua, window->getEffects());
                result["points"] = static_cast<int>(enchanting.getEnchantPoints(false));
                result["maxPoints"] = enchanting.getMaxEnchantValue();
                result["castCost"] = enchanting.getEffectiveCastCost();
                result["charge"] = enchanting.getGemCharge();
                result["successChance"] = std::clamp(enchanting.getEnchantChance(), 0, 100);
                result["price"] = enchanting.getEnchantPrice();
                return LuaUtil::makeReadOnly(result);
            };
            api["chooseEnchantingItem"] = [luaManager = context.mLuaManager](const LObject& item) {
                requireModeWindow<MWGui::EnchantingDialog>(MWGui::GM_Enchanting, "enchanting");
                MWWorld::Ptr ptr = requirePlayerItem(item);
                const auto type = ptr.getType();
                if (!ptr.getClass().getEnchantment(ptr).empty()
                    || (type != ESM::Armor::sRecordId && type != ESM::Clothing::sRecordId
                        && type != ESM::Weapon::sRecordId && type != ESM::Book::sRecordId)
                    || (type == ESM::Book::sRecordId && !ptr.get<ESM::Book>()->mBase->mData.mIsScroll))
                    throw std::runtime_error("That item can not be enchanted");
                addModeWindowAction<MWGui::EnchantingDialog>(
                    luaManager, MWGui::GM_Enchanting,
                    [item](MWGui::EnchantingDialog& window) {
                        MWWorld::Ptr ptr = item.ptrOrEmpty();
                        if (!ptr.isEmpty())
                            window.chooseItem(ptr);
                    },
                    "Choose enchanting item");
            };
            api["chooseSoulGem"] = [luaManager = context.mLuaManager](const LObject& item) {
                requireModeWindow<MWGui::EnchantingDialog>(MWGui::GM_Enchanting, "enchanting");
                MWWorld::Ptr ptr = requirePlayerItem(item);
                if (ptr.getType() != ESM::Miscellaneous::sRecordId || ptr.getCellRef().getSoul().empty())
                    throw std::runtime_error("That is not a filled soul gem");
                addModeWindowAction<MWGui::EnchantingDialog>(
                    luaManager, MWGui::GM_Enchanting,
                    [item](MWGui::EnchantingDialog& window) {
                        MWWorld::Ptr ptr = item.ptrOrEmpty();
                        if (!ptr.isEmpty())
                            window.chooseSoulGem(ptr);
                    },
                    "Choose soul gem");
            };
            api["nextEnchantmentType"] = [luaManager = context.mLuaManager]() {
                requireModeWindow<MWGui::EnchantingDialog>(MWGui::GM_Enchanting, "enchanting");
                addModeWindowAction<MWGui::EnchantingDialog>(
                    luaManager, MWGui::GM_Enchanting, [](MWGui::EnchantingDialog& window) { window.nextCastStyle(); },
                    "Next enchantment type");
            };
            api["enchant"] = [luaManager = context.mLuaManager](std::string_view name) {
                requireModeWindow<MWGui::EnchantingDialog>(MWGui::GM_Enchanting, "enchanting");
                addModeWindowAction<MWGui::EnchantingDialog>(
                    luaManager, MWGui::GM_Enchanting,
                    [name = std::string(name)](MWGui::EnchantingDialog& window) {
                        if (!name.empty())
                            window.setName(name);
                        window.buy();
                    },
                    "Enchant");
            };

            api["addMagicEffect"] = [luaManager = context.mLuaManager](const sol::table& params) {
                if (getEffectEditor() == nullptr)
                    throw std::runtime_error("Neither the spellmaking nor the enchanting window is open");
                ESM::ENAMstruct effect = effectFromTable(params);
                getEffectEditor()->checkEffect(effect);
                luaManager->addAction(
                    [effect] {
                        if (MWGui::EffectEditorBase* editor = getEffectEditor())
                        {
                            ESM::ENAMstruct checked = effect;
                            editor->checkEffect(checked);
                            editor->addEffect(checked);
                        }
                    },
                    "Add magic effect");
            };
            api["removeMagicEffect"] = [luaManager = context.mLuaManager](size_t index) {
                MWGui::EffectEditorBase* editor = getEffectEditor();
                if (editor == nullptr)
                    throw std::runtime_error("Neither the spellmaking nor the enchanting window is open");
                if (index < 1 || index > editor->getEffects().size())
                    throw std::runtime_error("No such effect");
                luaManager->addAction(
                    [index] {
                        if (MWGui::EffectEditorBase* editor = getEffectEditor())
                            if (index <= editor->getEffects().size())
                                editor->removeEffect(index - 1);
                    },
                    "Remove magic effect");
            };
        }

        void addDialogueApi(sol::table& api, const Context& context)
        {
            api["getDialogue"] = [](sol::this_state thisState) -> sol::object {
                const MWGui::DialogueWindow* dialogue = getDialogueWindow();
                if (dialogue == nullptr)
                    return sol::nil;
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                result["actor"] = LObject(dialogue->getActor());
                sol::table topics(lua, sol::create);
                for (const std::string& topic : dialogue->getKeywords())
                    topics.add(topic);
                result["topics"] = LuaUtil::makeReadOnly(topics);
                sol::table services(lua, sol::create);
                for (const std::string& service : dialogue->getServices())
                    services.add(service);
                result["services"] = LuaUtil::makeReadOnly(services);
                sol::table choices(lua, sol::create);
                for (const auto& [text, id] : dialogue->getChoices())
                {
                    sol::table choice(lua, sol::create);
                    choice["text"] = text;
                    choice["id"] = id;
                    choices.add(LuaUtil::makeReadOnly(choice));
                }
                result["choices"] = LuaUtil::makeReadOnly(choices);
                result["isOver"] = dialogue->isGoodbye();
                result["historySize"] = dialogue->getHistory().size();
                return LuaUtil::makeReadOnly(result);
            };
            api["getDialogueHistory"] = [](sol::this_state thisState, sol::optional<std::int64_t> first) {
                const MWGui::DialogueWindow& dialogue = requireDialogueWindow();
                sol::state_view lua(thisState);
                sol::table result(lua, sol::create);
                const auto& history = dialogue.getHistory();
                const auto start
                    = static_cast<size_t>(std::max<std::int64_t>(0, LuaUtil::fromLuaIndex(first.value_or(1))));
                for (size_t i = start; i < history.size(); ++i)
                {
                    sol::table entry(lua, sol::create);
                    entry["title"] = history[i]->getTitle();
                    entry["text"] = history[i]->mText;
                    result.add(LuaUtil::makeReadOnly(entry));
                }
                return LuaUtil::makeReadOnly(result);
            };
            api["selectDialogueTopic"] = [luaManager = context.mLuaManager](std::string_view topic) {
                const MWGui::DialogueWindow& dialogue = requireDialogueWindow();
                if (dialogue.isGoodbye())
                    throw std::runtime_error("The conversation is over; only goodbye is possible");
                if (!dialogue.getChoices().empty())
                    throw std::runtime_error("Answer the question first, with selectDialogueChoice");
                const auto& keywords = dialogue.getKeywords();
                const std::vector<std::string> services = dialogue.getServices();
                if (std::find(keywords.begin(), keywords.end(), topic) == keywords.end()
                    && std::find(services.begin(), services.end(), topic) == services.end())
                    throw std::runtime_error(std::format("'{}' is not an available topic or service", topic));
                addDialogueAction(
                    luaManager,
                    [topic = std::string(topic)](MWGui::DialogueWindow& window) { window.selectTopic(topic); },
                    "Select dialogue topic");
            };
            api["selectDialogueChoice"] = [luaManager = context.mLuaManager](int id) {
                const MWGui::DialogueWindow& dialogue = requireDialogueWindow();
                const auto& choices = dialogue.getChoices();
                if (std::none_of(
                        choices.begin(), choices.end(), [id](const auto& choice) { return choice.second == id; }))
                    throw std::runtime_error(std::format("{} is not an available choice", id));
                addDialogueAction(
                    luaManager, [id](MWGui::DialogueWindow& window) { window.selectChoice(id); },
                    "Select dialogue choice");
            };
            api["endDialogue"] = [luaManager = context.mLuaManager]() {
                requireDialogueWindow();
                addDialogueAction(
                    luaManager, [](MWGui::DialogueWindow& window) { window.selectGoodbye(); }, "End dialogue");
            };
        }
    }

    sol::table registerUiApi(const Context& context)
    {
        sol::state_view lua = context.sol();
        bool menu = context.mType == Context::Menu;

        MWBase::WindowManager* windowManager = MWBase::Environment::get().getWindowManager();

        sol::table api(lua, sol::create);
        api["CursorMode"]
            = LuaUtil::makeStrictReadOnly(LuaUtil::tableFromPairs<std::string_view, MWBase::CursorMode>(lua,
                { { "CONFINED", MWBase::CursorMode::Confined }, { "FREE", MWBase::CursorMode::Free },
                    { "LOCKED", MWBase::CursorMode::Locked } }));
        api["setCursorMode"] = [luaManager = context.mLuaManager](MWBase::CursorMode mode) {
            luaManager->addAction([mode] { MWBase::Environment::get().getInputManager()->setCursorMode(mode); });
        };
        api["getCursorMode"] = []() { return MWBase::Environment::get().getInputManager()->getCursorMode(); };
        api["setCursorPosition"] = [luaManager = context.mLuaManager](const Misc::FiniteVec2f& position) {
            luaManager->addAction([position = Misc::Convert::toOsg(glm::vec2(position))] {
                MWBase::Environment::get().getInputManager()->setCursorPosition(position);
            });
        };
        api["getCursorPosition"] = []() -> glm::vec2 {
            return Misc::Convert::toGlm(MWBase::Environment::get().getInputManager()->getCursorPosition());
        };
        api["setCursorVisible"] = [luaManager = context.mLuaManager](bool visible) {
            luaManager->addAction(
                [visible] { MWBase::Environment::get().getWindowManager()->setCursorVisible(visible); });
        };
        api["getCursorVisible"] = [windowManager]() { return windowManager->getCursorVisible(); };
        api["_setHudVisibility"] = [luaManager = context.mLuaManager](bool state) {
            luaManager->addAction([state] { MWBase::Environment::get().getWindowManager()->setHudVisibility(state); });
        };
        api["_isHudVisible"] = []() -> bool { return MWBase::Environment::get().getWindowManager()->isHudVisible(); };
        api["_getDefaultFontSize"] = []() -> int { return Settings::gui().mFontSize; };
        api["showMessage"]
            = [luaManager = context.mLuaManager](std::string_view message, const sol::optional<sol::table>& options) {
                  MWGui::ShowInDialogueMode mode = MWGui::ShowInDialogueMode_IfPossible;
                  if (options.has_value())
                  {
                      auto showInDialogue = options->get<sol::optional<bool>>("showInDialogue");
                      if (showInDialogue.has_value())
                      {
                          if (*showInDialogue)
                              mode = MWGui::ShowInDialogueMode_Only;
                          else
                              mode = MWGui::ShowInDialogueMode_Never;
                      }
                  }
                  luaManager->addUIMessage(message, mode);
              };

        api["_showInteractiveMessage"] = [windowManager](std::string_view message, sol::optional<sol::table>) {
            windowManager->interactiveMessageBox(message, { "#{Interface:OK}" });
        };
        api["CONSOLE_COLOR"] = LuaUtil::makeStrictReadOnly(LuaUtil::tableFromPairs<std::string, Misc::Color>(lua,
            {
                { "Default", Misc::Color::fromHex(MWBase::WindowManager::sConsoleColor_Default.substr(1)) },
                { "Error", Misc::Color::fromHex(MWBase::WindowManager::sConsoleColor_Error.substr(1)) },
                { "Success", Misc::Color::fromHex(MWBase::WindowManager::sConsoleColor_Success.substr(1)) },
                { "Info", Misc::Color::fromHex(MWBase::WindowManager::sConsoleColor_Info.substr(1)) },
            }));
        api["printToConsole"] = [luaManager = context.mLuaManager](std::string_view message, const Misc::Color& color) {
            luaManager->addInGameConsoleMessage(std::format("{}\n", message), color);
        };
        api["setConsoleMode"] = [luaManager = context.mLuaManager, windowManager](std::string_view mode) {
            luaManager->addAction([mode = std::string(mode), windowManager] { windowManager->setConsoleMode(mode); });
        };
        api["getConsoleMode"] = [windowManager]() -> std::string_view { return windowManager->getConsoleMode(); };
        api["setConsoleSelectedObject"] = [luaManager = context.mLuaManager, windowManager](const sol::object& obj) {
            if (obj == sol::nil)
                luaManager->addAction([windowManager] { windowManager->setConsoleSelectedObject(MWWorld::Ptr()); });
            else
            {
                if (!obj.is<LObject>())
                    throw std::runtime_error("Game object expected");
                luaManager->addAction(
                    [windowManager, obj = obj.as<LObject>()] { windowManager->setConsoleSelectedObject(obj.ptr()); });
            }
        };
        api["content"] = LuaUi::loadContentConstructor(context.mLua);

        api["create"]
            = [luaManager = context.mLuaManager, menu](const sol::table& layout, sol::optional<sol::table> options) {
                  auto element = LuaUi::Element::make(layout, menu, options, luaManager->uiResourceManager());
                  luaManager->addAction([element] { element->create(); }, "Create UI");
                  return element;
              };

        api["getElements"] = [menu](sol::this_state thisState, sol::optional<std::string_view> layer) {
            sol::table res(thisState, sol::create);
            std::unordered_map<MyGUI::ILayerNode*, std::vector<std::shared_ptr<LuaUi::Element>>> elementsByLayerNode;
            LuaUi::Element::forEachShared(menu, [&](const std::shared_ptr<LuaUi::Element>& element) {
                if ((element->mState != LuaUi::Element::Created && element->mState != LuaUi::Element::Update)
                    || element->mRoot == nullptr)
                    return;

                MyGUI::ILayer* elementLayer = nullptr;
                MyGUI::ILayerNode* layerNode = nullptr;
                for (LuaUi::WidgetExtension* ext = element->mRoot; ext != nullptr && elementLayer == nullptr;
                     ext = ext->getParent())
                {
                    elementLayer = ext->widget()->getLayer();
                    layerNode = ext->widget()->getLayerNode();
                }

                if (!elementLayer)
                    return;

                if (layer && elementLayer->getName() != *layer)
                    return;

                elementsByLayerNode[layerNode].push_back(element);
            });

            size_t index = 1;
            const auto appendLayer = [&](MyGUI::ILayer* currentLayer) {
                for (size_t nodeIndex = 0; nodeIndex < currentLayer->getLayerNodeCount(); ++nodeIndex)
                {
                    const auto it = elementsByLayerNode.find(currentLayer->getLayerNodeAt(nodeIndex));
                    if (it == elementsByLayerNode.end())
                        continue;
                    for (std::shared_ptr<LuaUi::Element>& element : it->second)
                        res[index++] = std::move(element);
                    elementsByLayerNode.erase(it);
                }
            };

            MyGUI::LayerManager& layerManager = MyGUI::LayerManager::getInstance();
            for (size_t layerIndex = 0; layerIndex < layerManager.getLayerCount(); ++layerIndex)
            {
                MyGUI::ILayer* currentLayer = layerManager.getLayer(layerIndex);
                if (!layer || currentLayer->getName() == *layer)
                    appendLayer(currentLayer);
            }

            // A layer node may be absent or disappear between a UI update and this query. Preserve these Elements
            // rather than omitting them, but their render order is no longer available
            for (auto& [_, elements] : elementsByLayerNode)
                for (std::shared_ptr<LuaUi::Element>& element : elements)
                    res[index++] = std::move(element);
            return res;
        };

        api["updateAll"] = [luaManager = context.mLuaManager, menu]() {
            LuaUi::Element::forEach(menu, [](LuaUi::Element* e) {
                if (e->mState == LuaUi::Element::Created)
                    e->mState = LuaUi::Element::Update;
            });
            luaManager->addAction([menu]() { LuaUi::Element::forEach(menu, [](LuaUi::Element* e) { e->update(); }); },
                "Update all menu UI elements");
        };
        api["_getMenuTransparency"] = []() -> float { return Settings::gui().mMenuTransparency; };

        sol::table layersTable(lua, sol::create);
        layersTable["indexOf"] = [](std::string_view name) -> sol::optional<size_t> {
            size_t index = LuaUi::Layer::indexOf(name);
            if (index == LuaUi::Layer::count())
                return sol::nullopt;
            else
                return LuaUtil::toLuaIndex(index);
        };
        layersTable["insertAfter"] = [context](std::string afterName, std::string name, const sol::object& opt) {
            LuaUi::Layer::Options options;
            options.mInteractive = LuaUtil::getValueOrDefault(LuaUtil::getFieldOrNil(opt, "interactive"), true);
            context.mLuaManager->addAction(
                [afterName = std::move(afterName), name = std::move(name), options]() {
                    size_t index = LuaUi::Layer::indexOf(afterName);
                    if (index == LuaUi::Layer::count())
                        throw std::logic_error(std::format("Couldn't insert after non-existent layer {}", afterName));
                    LuaUi::Layer::insert(index + 1, name, options);
                },
                "Insert after UI layer");
        };
        layersTable["insertBefore"] = [context](std::string beforeName, std::string name, const sol::object& opt) {
            LuaUi::Layer::Options options;
            options.mInteractive = LuaUtil::getValueOrDefault(LuaUtil::getFieldOrNil(opt, "interactive"), true);
            context.mLuaManager->addAction(
                [beforeName = std::move(beforeName), name = std::move(name), options]() {
                    size_t index = LuaUi::Layer::indexOf(beforeName);
                    if (index == LuaUi::Layer::count())
                        throw std::logic_error(std::format("Couldn't insert before non-existent layer {}", beforeName));
                    LuaUi::Layer::insert(index, name, options);
                },
                "Insert before UI layer");
        };
        sol::table layers = LuaUtil::makeReadOnly(layersTable);
        sol::table layersMeta = layers[sol::metatable_key];
        layersMeta[sol::meta_function::length] = []() { return LuaUi::Layer::count(); };
        layersMeta[sol::meta_function::index] = sol::overload(
            [](const sol::object& self, size_t index) {
                index = LuaUtil::fromLuaIndex(index);
                return LuaUi::Layer(index);
            },
            [layersTable](
                const sol::object& self, std::string_view key) { return layersTable.raw_get<sol::object>(key); });
        {
            auto pairs = [layers](const sol::object&) {
                auto next = [](const sol::table& l, size_t i) -> sol::optional<std::tuple<size_t, LuaUi::Layer>> {
                    if (i < LuaUi::Layer::count())
                        return std::make_tuple(i + 1, LuaUi::Layer(i));
                    else
                        return sol::nullopt;
                };
                return std::make_tuple(next, layers, 0);
            };
            layersMeta[sol::meta_function::pairs] = pairs;
            layersMeta[sol::meta_function::ipairs] = pairs;
        }
        api["layers"] = layers;

        sol::table typeTable(lua, sol::create);
        for (const auto& it : LuaUi::widgetTypeToName())
            typeTable.set(it.second, it.first);
        api["TYPE"] = LuaUtil::makeStrictReadOnly(typeTable);

        api["ALIGNMENT"] = LuaUtil::makeStrictReadOnly(LuaUtil::tableFromPairs<std::string_view, LuaUi::Alignment>(lua,
            { { "Start", LuaUi::Alignment::Start }, { "Center", LuaUi::Alignment::Center },
                { "End", LuaUi::Alignment::End } }));

        api["registerSettingsPage"] = &LuaUi::registerSettingsPage;
        api["removeSettingsPage"] = &LuaUi::removeSettingsPage;

        api["texture"] = [luaManager = context.mLuaManager](const sol::table& options) {
            LuaUi::TextureData data;
            sol::object path = LuaUtil::getFieldOrNil(options, "path");
            if (path.is<std::string>())
                data.mPath = VFS::Path::Normalized(path.as<std::string>());
            if (data.mPath.empty())
                throw std::logic_error("Invalid texture path");
            sol::object offset = LuaUtil::getFieldOrNil(options, "offset");
            if (offset.is<glm::vec2>())
                data.mOffset = offset.as<glm::vec2>();
            sol::object size = LuaUtil::getFieldOrNil(options, "size");
            if (size.is<glm::vec2>())
                data.mSize = size.as<glm::vec2>();
            return luaManager->uiResourceManager()->registerTexture(std::move(data));
        };

        api["cursor"] = [luaManager = context.mLuaManager, menu](const sol::table& options) {
            LuaUi::CursorData data;
            data.mName = options.get_or("name", std::string());
            sol::object path = LuaUtil::getFieldOrNil(options, "path");
            if (path.is<std::string>())
                data.mPath = VFS::Path::Normalized(path.as<std::string>());
            if (data.mPath.empty())
                throw std::logic_error("Invalid cursor path");
            if (!MWBase::Environment::get().getResourceSystem()->getVFS()->exists(data.mPath))
                throw std::logic_error("Cursor texture does not exist: " + std::string(data.mPath));

            sol::object size = LuaUtil::getFieldOrNil(options, "size");
            sol::object hotspot = LuaUtil::getFieldOrNil(options, "hotspot");
            if (!size.is<glm::vec2>() || !hotspot.is<glm::vec2>())
                throw std::logic_error("Cursor size and hotspot must be vectors");
            data.mSize = size.as<glm::vec2>();
            data.mHotspot = hotspot.as<glm::vec2>();
            data.mPersistent = menu;

            sol::optional<Misc::FiniteDouble> rotation = options.get<sol::optional<Misc::FiniteDouble>>("rotation");
            if (rotation)
            {
                constexpr double fullTurn = 2 * std::numbers::pi;
                data.mRotation = std::fmod(static_cast<double>(*rotation), fullTurn);
                if (data.mRotation < 0)
                    data.mRotation += fullTurn;
            }

            auto integral = [](float value) { return std::isfinite(value) && std::floor(value) == value; };
            if (!integral(data.mSize.x) || !integral(data.mSize.y) || !integral(data.mHotspot.x)
                || !integral(data.mHotspot.y) || data.mSize.x <= 0 || data.mSize.y <= 0 || data.mHotspot.x < 0
                || data.mHotspot.y < 0 || data.mHotspot.x >= data.mSize.x || data.mHotspot.y >= data.mSize.y)
                throw std::logic_error("Invalid cursor size or hotspot");
            if (data.mSize.x > sMaxCursorSize || data.mSize.y > sMaxCursorSize)
                throw std::logic_error("Cursor size cannot exceed 128 pixels");

            auto cursor = luaManager->uiResourceManager()->registerCursor(std::move(data));
            luaManager->addAction([cursor] {
                MWBase::Environment::get().getWindowManager()->createLuaCursor(cursor->resourceName(),
                    std::string(cursor->mPath), static_cast<int>(cursor->mSize.x), static_cast<int>(cursor->mSize.y),
                    static_cast<int>(cursor->mHotspot.x), static_cast<int>(cursor->mHotspot.y),
                    -cursor->mRotation * 180.0 / std::numbers::pi);
                auto updateCursors = [](LuaUi::Element* element) {
                    if (element->mRoot)
                        element->mRoot->updateCursors();
                };
                LuaUi::Element::forEach(true, updateCursors);
                LuaUi::Element::forEach(false, updateCursors);
                LuaUi::WidgetExtension::refreshCursor();
            });
            return cursor;
        };

        api["setCursor"] = [luaManager = context.mLuaManager](const sol::object& value) {
            std::shared_ptr<LuaUi::CursorResource> cursor;
            if (value != sol::nil)
            {
                // The check of a by-value shared_ptr reads the destructor slot of a unique usertype before it
                // compares the metatable, past the end of a smaller userdata. The check of a reference does not.
                if (!value.is<const std::shared_ptr<LuaUi::CursorResource>&>())
                    throw std::runtime_error("CursorResource or nil expected");
                cursor = value.as<const std::shared_ptr<LuaUi::CursorResource>&>();
            }
            luaManager->addAction([cursor = std::move(cursor)] {
                MWBase::Environment::get().getWindowManager()->setLuaCursorOverride(
                    cursor ? cursor->resourceName() : "");
            });
        };
        api["getCursor"] = [luaManager = context.mLuaManager, windowManager, menu]() {
            auto cursor = luaManager->uiResourceManager()->findCursor(windowManager->getCurrentCursorName());
            return cursor && (!menu || cursor->mPersistent) ? std::move(cursor) : nullptr;
        };

        api["screenSize"] = []() {
            return glm::vec2(
                static_cast<float>(Settings::video().mResolutionX), static_cast<float>(Settings::video().mResolutionY));
        };

        api["_getAllUiModes"] = [](sol::this_state thisState) {
            sol::table res(thisState, sol::create);
            for (const auto& [_, name] : modeToName)
                res[name] = name;
            return res;
        };
        api["_getUiModeStack"] = [windowManager](sol::this_state thisState) {
            sol::table res(thisState, sol::create);
            int i = 1;
            for (MWGui::GuiMode m : windowManager->getGuiModeStack())
                res[i++] = modeToName.at(m);
            return res;
        };
        api["_setUiModeStack"]
            = [windowManager, luaManager = context.mLuaManager](sol::table modes, sol::optional<LObject> arg) {
                  std::vector<MWGui::GuiMode> newStack(modes.size());
                  for (unsigned i = 0; i < newStack.size(); ++i)
                      newStack[i] = nameToMode.at(LuaUtil::cast<std::string_view>(modes[LuaUtil::toLuaIndex(i)]));
                  if (MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_NoGame)
                      for (MWGui::GuiMode mode : newStack)
                          if (!isAllowedWithoutGame(mode))
                              throw std::logic_error(
                                  std::format("Can't open UI mode {} when no game is loaded", modeToName.at(mode)));
                  luaManager->addAction(
                      [windowManager, newStack = std::move(newStack), arg = std::move(arg)]() {
                          MWWorld::Ptr ptr;
                          if (arg.has_value())
                              ptr = arg->ptr();
                          const std::vector<MWGui::GuiMode>& stack = windowManager->getGuiModeStack();
                          size_t common = 0;
                          while (common < std::min(stack.size(), newStack.size()) && stack[common] == newStack[common])
                              common++;
                          // TODO: Maybe disallow opening/closing special modes (main menu, settings, loading screen)
                          // from player scripts. Add new Lua context "menu" that can do it.
                          for (size_t i = stack.size() - common; i > 0; i--)
                              windowManager->popGuiMode(true);
                          if (common == newStack.size() && !newStack.empty() && arg.has_value())
                              windowManager->pushGuiMode(newStack.back(), ptr);
                          for (size_t i = common; i < newStack.size(); ++i)
                              windowManager->pushGuiMode(newStack[i], ptr);
                      },
                      "Set UI modes");
              };
        api["_getAllWindowIds"] = [windowManager](sol::this_state thisState) {
            sol::table res(thisState, sol::create);
            for (std::string_view name : windowManager->getAllWindowIds())
                res[name] = name;
            return res;
        };
        api["_getAllowedWindows"] = [windowManager](sol::this_state thisState, std::string_view mode) {
            sol::table res(thisState, sol::create);
            for (std::string_view name : windowManager->getAllowedWindowIds(nameToMode.at(mode)))
                res[name] = name;
            return res;
        };
        api["_setWindowDisabled"]
            = [windowManager, luaManager = context.mLuaManager](std::string window, bool disabled) {
                  luaManager->addAction(
                      [=, window = std::move(window)]() { windowManager->setDisabledByLua(window, disabled); });
              };
        api["_isWindowVisible"]
            = [windowManager](std::string_view window) { return windowManager->isWindowVisible(window); };

        // TODO
        // api["_showMouseCursor"] = [](bool) {};

        if (!menu)
        {
            addDialogueApi(api, context);
            addServiceApi(api, context);
            addContainerApi(api, context);
            addBookApi(api, context);
            addRestApi(api, context);
            addCraftingApi(api, context);
        }

        return api;
    }

    sol::table initUserInterfacePackage(const Context& context)
    {
        if (context.initializeOnce("openmw_ui_usertypes"))
        {
            auto textureResource = context.sol().new_usertype<LuaUi::TextureResource>("TextureResource");
            textureResource[sol::meta_function::to_string] = [](const LuaUi::TextureResource& resource) {
                return std::format("TextureResource[{}]", resource.mPath.value());
            };
            textureResource["path"] = sol::readonly_property(
                [](const LuaUi::TextureResource& resource) -> std::string_view { return resource.mPath; });
            textureResource["offset"]
                = sol::readonly_property([](const LuaUi::TextureResource& resource) { return resource.mOffset; });
            textureResource["size"]
                = sol::readonly_property([](const LuaUi::TextureResource& resource) { return resource.mSize; });

            auto cursorResource = context.sol().new_usertype<LuaUi::CursorResource>("CursorResource");
            cursorResource[sol::meta_function::equal_to] = &LuaUi::CursorResource::operator==;
            cursorResource[sol::meta_function::to_string]
                = [](const LuaUi::CursorResource& resource) { return "CursorResource[" + resource.mName + "]"; };
            cursorResource["name"] = sol::readonly_property(
                [](const LuaUi::CursorResource& resource) -> std::string_view { return resource.mName; });
            cursorResource["path"] = sol::readonly_property(
                [](const LuaUi::CursorResource& resource) -> std::string_view { return resource.mPath; });
            cursorResource["size"]
                = sol::readonly_property([](const LuaUi::CursorResource& resource) { return resource.mSize; });
            cursorResource["hotspot"]
                = sol::readonly_property([](const LuaUi::CursorResource& resource) { return resource.mHotspot; });
            cursorResource["rotation"]
                = sol::readonly_property([](const LuaUi::CursorResource& resource) { return resource.mRotation; });

            auto uiElement = context.sol().new_usertype<LuaUi::Element>("UiElement");
            uiElement[sol::meta_function::to_string] = [](const LuaUi::Element& element) {
                std::stringstream res;
                res << "UiElement";
                if (element.mLayer != "")
                    res << "[" << element.mLayer << "]";
                return res.str();
            };
            uiElement["layout"] = sol::property([](const LuaUi::Element& element) { return element.mLayout; },
                [](LuaUi::Element& element, const sol::main_table& layout) { element.mLayout = layout; });
            uiElement["update"] = [luaManager = context.mLuaManager](const std::shared_ptr<LuaUi::Element>& element) {
                if (element->mState != LuaUi::Element::Created)
                    return;
                luaManager->addAction([element] { element->update(); }, "Update UI");
                element->mState = LuaUi::Element::Update;
            };
            uiElement["destroy"] = [luaManager = context.mLuaManager](const std::shared_ptr<LuaUi::Element>& element) {
                if (element->mState == LuaUi::Element::Destroyed)
                    return;
                luaManager->addAction([element] { LuaUi::Element::erase(element.get()); }, "Destroy UI");
                element->mState = LuaUi::Element::Destroy;
            };

            auto uiLayer = context.sol().new_usertype<LuaUi::Layer>("UiLayer");
            uiLayer["name"]
                = sol::readonly_property([](LuaUi::Layer& self) -> std::string_view { return self.name(); });
            uiLayer["size"] = sol::readonly_property([](LuaUi::Layer& self) { return self.size(); });
            uiLayer[sol::meta_function::to_string]
                = [](LuaUi::Layer& self) { return std::format("UiLayer({})", self.name()); };
        }

        sol::object cached = context.getTypePackage("openmw_ui");
        if (cached != sol::nil)
            return cached;
        else
        {
            sol::table api = LuaUtil::makeReadOnly(registerUiApi(context));
            return context.setTypePackage(api, "openmw_ui");
        }
    }
}
