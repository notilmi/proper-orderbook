#include "orderbook/orderbook.hpp"

#include <iso646.h>

namespace ilmi::orderbook {
    auto Orderbook::add_order(const Order &incoming) -> void {
        switch (incoming.side) {
            case Side::Buy:
                this->match(this->bids_, this->asks_, incoming);
                if (incoming.quantity > 0 && incoming.type == OrderType::Limit) {
                    this->rest_order(this->bids_, incoming);
                }
                break;
            case Side::Sell:
                this->match(this->asks_, this->bids_, incoming);
                if (incoming.quantity > 0 && incoming.type == OrderType::Limit) {
                    this->rest_order(this->asks_, incoming);
                }
                break;
        }
    }

    auto Orderbook::match(PriceBook auto &counter_book, PriceBook auto &book, const Order &incoming) -> void {
        // When adding find a price match in the counter_book
        // for bids (asks.price <= price) for asks (bids.price >= price)
        // If match found then define the fill_qty then loop through the price_level

        //      Outer Loop:
        //      While remaining_qty > 0 and counter_book is not empty and the best price crosses (which implies there's price match)
        //              Do Inner Loop:
        //              While remaining_qty > 0 and counter level.orders is not empty
        //              Define fill_qty (to fill) which is min(remaining_qty, resting.quantity)
        //              Subtract fill_qty from the remaining_qty and resting.quantity, and level.total_volume
        //              If resting.quantity == 0 erase resting from level.orders and order ptr
        //
        //      If level.orders.empty() erase the price level from counter_book and continue the outer loop
        //      to the next price level
        //
        // After the outer loop if remaining_qty > 0, rest the remainder (remaining_qty) in the book

        auto remaining_qty = incoming.quantity;
        auto crosses = [&](Price best_price) -> bool {
            if (incoming.type == OrderType::Market) {
                return true;
            }
            return (incoming.side == Side::Buy)
                       ? (best_price <= incoming.price)
                       : (best_price >= incoming.price);
        };

        while (remaining_qty > 0 && !counter_book.empty()) {
            auto level_it = counter_book.begin();
            if (!crosses(level_it->first)) {
                break; // No match
            }

            PriceLevel &level = level_it->second;
            while (incoming.quantity > 0 && !counter_book.empty()) {
                auto &resting = level.orders.front();
                auto fill_qty = std::min(incoming.quantity, resting.quantity);

                incoming.quantity -= fill_qty;
                resting.quantity -= fill_qty;
                level.total_volume -= fill_qty;

                // If no resting left
                if (resting.quantity == 0) {
                    // Remove order from map and orders list
                    this->orders_.erase(resting.id);
                    level.orders.pop_front();
                }

                // If Incoming still not empty and counter_book still have offer then continue
            }

            // If the level run out of offer then delete the level from the ctr book
            if (level.orders.empty()) {
                counter_book.erase(level_it);
            }
        }
    }

    auto Orderbook::rest_order(PriceBook auto &book, const Order &order) -> void {
        PriceLevel &price_level = book[order.price];
        auto order_it = price_level.orders.insert(price_level.orders.end(), order);

        price_level.total_volume += order.quantity;
        this->orders_[order.id] = order_it;
    }

    auto Orderbook::cancel_from(PriceBook auto &book, OrderList::iterator order_it) -> bool {
        auto level_it = book.find(order_it->price);
        if (level_it == book.end()) {
            return false;
        }

        auto &level = level_it->second;
        level.total_volume -= order_it->quantity;
        level.orders.erase(order_it);

        if (level.orders.empty()) {
            book.erase(level_it);
        }

        return true;
    }

    auto Orderbook::volume_in(const PriceBook auto &book, Price price) -> Quantity {
        auto level_it = book.find(price);
        if (level_it == book.end()) {
            return 0;
        }
        return level_it->second.total_volume;
    }

    auto Orderbook::cancel_order(OrderId id) -> bool {
        auto lookup_it = this->orders_.find(id);
        if (lookup_it == this->orders_.end()) {
            return false;
        }

        auto order_it = lookup_it->second;
        bool removed = (order_it->side == Side::Buy)
                           ? this->cancel_from(this->bids_, order_it)
                           : this->cancel_from(this->asks_, order_it);

        if (removed) {
            this->orders_.erase(lookup_it);
        }

        return removed;
    }

    auto Orderbook::best_bid() const -> std::optional<Price> {
        if (this->bids_.empty()) {
            return std::nullopt;
        }
        return this->bids_.begin()->first;
    }

    auto Orderbook::best_ask() const -> std::optional<Price> {
        if (this->asks_.empty()) {
            return std::nullopt;
        }
        return this->asks_.begin()->first;
    }


    auto Orderbook::volume_at(Side side, Price price) const -> Quantity {
        return (side == Side::Buy)
                   ? volume_in(this->bids_, price)
                   : volume_in(this->asks_, price);
    }

    auto Orderbook::contains(OrderId id) const -> bool {
        auto order_it = this->orders_.find(id);
        if (order_it == this->orders_.end()) {
            return false;
        }
        return true;
    }

    auto Orderbook::size() const -> std::size_t {
        return this->orders_.size();
    }

    auto Orderbook::empty() const -> bool {
        return this->orders_.empty();
    }
}
