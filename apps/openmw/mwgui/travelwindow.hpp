#ifndef MWGUI_TravelWINDOW_H
#define MWGUI_TravelWINDOW_H

#include <string>
#include <string_view>
#include <vector>

#include "referenceinterface.hpp"
#include "windowbase.hpp"

namespace MyGUI
{
    class Gui;
    class Widget;
}

namespace MWGui
{
    class TravelWindow : public ReferenceInterface, public WindowBase
    {
    public:
        TravelWindow();

        void setPtr(const MWWorld::Ptr& actor) override;

        std::string_view getWindowIdForLua() const override { return "Travel"; }

        // What a player sees in the window, and the choice a player can make, for Lua scripts.
        struct Destination
        {
            std::string mName;
            int mPrice;
            bool mAffordable;
        };
        const MWWorld::Ptr& getActor() const { return mPtr; }
        std::vector<Destination> getDestinations() const;
        /// Travel to the destination with the given name, as if clicked. Does nothing if it is not affordable.
        void selectDestination(std::string_view name);

    protected:
        MyGUI::Button* mCancelButton;
        MyGUI::TextBox* mPlayerGold;

        std::vector<MyGUI::Button*> mDestinationButtons;

        MyGUI::ScrollView* mDestinationsView;

        void onCancelButtonClicked(MyGUI::Widget* sender);
        void onTravelButtonClick(MyGUI::Widget* sender);
        void onMouseWheel(MyGUI::Widget* sender, int rel);
        void addDestination(const ESM::RefId& name, const ESM::Position& pos, bool interior);
        void clearDestinations();
        int mCurrentY;

        void updateLabels();

        void onReferenceUnavailable() override;

    private:
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        size_t mControllerFocus = 0;
    };
}

#endif
