#ifndef OPENMW_MWGUI_MERCHANTREPAIR_H
#define OPENMW_MWGUI_MERCHANTREPAIR_H

#include "../mwworld/ptr.hpp"
#include "serviceoffers.hpp"
#include "windowbase.hpp"

namespace MWGui
{

    class MerchantRepair : public WindowBase, public ServiceOffers
    {
    public:
        MerchantRepair();

        void onOpen() override;

        void setPtr(const MWWorld::Ptr& actor) override;

        std::string_view getWindowIdForLua() const override { return "MerchantRepair"; }

        MWWorld::Ptr getServiceActor() const override { return mActor; }
        /// Offer ids are the ids Lua scripts know the items by.
        std::vector<ServiceOffer> getOffers() const override;
        void selectOffer(std::string_view id) override;

    private:
        MyGUI::ScrollView* mList;
        MyGUI::Button* mOkButton;
        MyGUI::TextBox* mGoldLabel;
        /// List of enabled/repairable items and their index in the full list.
        std::vector<std::pair<MyGUI::Button*, size_t>> mButtons;

        MWWorld::Ptr mActor;

        size_t mControllerFocus = 0;

    protected:
        void onMouseWheel(MyGUI::Widget* sender, int rel);
        void onRepairButtonClick(MyGUI::Widget* sender);
        void onOkButtonClick(MyGUI::Widget* sender);
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
    };

}

#endif
