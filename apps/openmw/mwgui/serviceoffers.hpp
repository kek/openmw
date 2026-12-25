#ifndef MWGUI_SERVICEOFFERS_H
#define MWGUI_SERVICEOFFERS_H

#include <string>
#include <string_view>
#include <vector>

#include "../mwworld/ptr.hpp"

namespace MWGui
{
    /// One choice in a service window (a destination, a skill, a spell, an item to repair), as the player sees it.
    struct ServiceOffer
    {
        std::string mId;
        std::string mName;
        int mPrice;
        /// False if selecting it would only show a refusal, for example for lack of gold.
        bool mAvailable;
        /// The item the offer is about, if any.
        MWWorld::Ptr mItem;
    };

    /// A service window whose offers Lua scripts can read and choose, as a player would click them.
    class ServiceOffers
    {
    public:
        virtual ~ServiceOffers() = default;

        virtual MWWorld::Ptr getServiceActor() const = 0;
        virtual std::vector<ServiceOffer> getOffers() const = 0;
        /// Select the offer with the given id, as if clicked. Does nothing if it is not available.
        virtual void selectOffer(std::string_view id) = 0;
    };
}

#endif
