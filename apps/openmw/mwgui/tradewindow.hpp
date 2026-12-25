#ifndef MWGUI_TRADEWINDOW_H
#define MWGUI_TRADEWINDOW_H

#include <optional>
#include <vector>

#include "referenceinterface.hpp"
#include "windowbase.hpp"

namespace Gui
{
    class NumericEditBox;
}

namespace MyGUI
{
    class ControllerItem;
}

namespace MWGui
{
    class ItemView;
    class SortFilterItemModel;
    class TradeItemModel;

    class TradeWindow : public WindowBase, public ReferenceInterface
    {
    public:
        TradeWindow();

        void setPtr(const MWWorld::Ptr& actor) override;

        void onClose() override;
        void onFrame(float dt) override;
        void clear() override { resetReference(); }

        bool exit() override;

        void resetReference() override;

        void onDeleteCustomData(const MWWorld::Ptr& ptr) override;

        void updateItemView();

        void onInventoryUpdate(const MWWorld::Ptr& ptr) override;

        typedef MyGUI::delegates::MultiDelegate<> EventHandle_TradeDone;
        EventHandle_TradeDone eventTradeDone;

        std::string_view getWindowIdForLua() const override { return "Trade"; }

        /// An item stack in the barter, for Lua scripts. The price is for one item, as offered now.
        struct BarterItem
        {
            MWWorld::Ptr mItem;
            size_t mCount;
            int mPrice;
        };
        const MWWorld::Ptr& getActor() const { return mPtr; }
        /// Items the merchant sells, not counting those already in the deal.
        std::vector<BarterItem> getMerchantItems() const;
        /// Items the player can sell to this merchant, not counting those already in the deal. Skips equipped items.
        std::vector<BarterItem> getPlayerItems() const;
        /// Items the player is buying and selling in the current deal.
        std::vector<BarterItem> getBuying() const;
        std::vector<BarterItem> getSelling() const;
        /// Gold the merchant pays the player if the deal is accepted; negative if the player pays.
        int getBalance() const { return mCurrentBalance; }
        /// The balance at the merchant's prices, before any haggling.
        int getMerchantOffer() const { return mCurrentMerchantOffer; }
        int getMerchantGold() const;
        /// Add up to count of the item to the deal, as if it were clicked: buy it if the merchant sells it, sell it
        /// if the player can sell it. Returns false if neither.
        bool addToDeal(const MWWorld::Ptr& item, size_t count);
        /// Take up to count of the item back out of the deal, as if it were clicked. Returns false if not in the deal.
        bool removeFromDeal(const MWWorld::Ptr& item, size_t count);
        /// Offer the deal, as if Offer was clicked. With a balance, haggle first, as if it was typed in.
        void offerDeal(std::optional<int> balance);

        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        void setActiveControllerWindow(bool active) override;

    private:
        friend class InventoryWindow;

        ItemView* mItemView;
        SortFilterItemModel* mSortModel;
        TradeItemModel* mTradeModel;

        static const float sBalanceChangeInitialPause; // in seconds
        static const float sBalanceChangeInterval; // in seconds

        MyGUI::Button* mFilterAll;
        MyGUI::Button* mFilterWeapon;
        MyGUI::Button* mFilterApparel;
        MyGUI::Button* mFilterMagic;
        MyGUI::Button* mFilterMisc;

        MyGUI::EditBox* mFilterEdit;

        MyGUI::Button* mIncreaseButton;
        MyGUI::Button* mDecreaseButton;
        MyGUI::TextBox* mTotalBalanceLabel;
        Gui::NumericEditBox* mTotalBalance;

        MyGUI::Widget* mBottomPane;

        MyGUI::Button* mMaxSaleButton;
        MyGUI::Button* mCancelButton;
        MyGUI::Button* mOfferButton;
        MyGUI::TextBox* mPlayerGold;
        MyGUI::TextBox* mMerchantGold;

        int mItemToSell;

        int mCurrentBalance;
        int mCurrentMerchantOffer;

        bool mUpdateNextFrame;

        void updateOffer();

        void onItemSelected(int index);
        void sellItem(MyGUI::Widget* sender, std::size_t count);

        void borrowItem(int index, size_t count);
        void returnItem(int index, size_t count);

        int getMerchantServices();

        void onFilterChanged(MyGUI::Widget* sender);
        void onNameFilterChanged(MyGUI::EditBox* sender);
        void onOfferButtonClicked(MyGUI::Widget* sender);
        void onAccept(MyGUI::EditBox* sender);
        void onCancelButtonClicked(MyGUI::Widget* sender);
        void onMaxSaleButtonClicked(MyGUI::Widget* sender);
        void onIncreaseButtonPressed(MyGUI::Widget* sender, int left, int top, MyGUI::MouseButton id);
        void onDecreaseButtonPressed(MyGUI::Widget* sender, int left, int top, MyGUI::MouseButton id);
        void onBalanceButtonReleased(MyGUI::Widget* sender, int left, int top, MyGUI::MouseButton id);
        void onBalanceValueChanged(int value);
        void onRepeatClick(MyGUI::Widget* widget, MyGUI::ControllerItem* controller);
        void onOfferSubmitted(MyGUI::Widget* sender, size_t offerAmount);

        void addRepeatController(MyGUI::Widget* widget);

        void onIncreaseButtonTriggered();
        void onDecreaseButtonTriggered();

        void addOrRemoveGold(int gold, const MWWorld::Ptr& actor);

        void updateLabels();

        void onReferenceUnavailable() override;
    };
}

#endif
