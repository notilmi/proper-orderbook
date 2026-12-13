#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace ilmi::orderbook
{
    using OrderId = std::uint64_t;
    using Price = std::int64_t;
    using Quantity = std::uint64_t;

    enum class Side : std::uint8_t
    {
        Buy,
        Sell
    };

    enum class OrderType : std::uint8_t
    {
        Limit,
        Market
    };

    struct Order
    {
        OrderId id{};
        Side side{Side::Buy};
        OrderType type{OrderType::Limit};
        Price price{};
        mutable Quantity quantity{};
    };

    using OrderList = std::list<Order>;

    struct PriceLevel
    {
        OrderList orders;
        Quantity total_volume{};
    };


    struct Trade
    {
        OrderId buy_order_id{};
        OrderId sell_order_id{};
        Price price{};
        Quantity quantity{};
    };

    template <typename T>
    concept PriceBook = requires(T& book, const T& cbook, Price price, typename T::iterator it)
    {
        requires std::same_as<typename T::key_type, Price>;
        requires std::same_as<typename T::mapped_type, PriceLevel>;
        { cbook.empty() } -> std::same_as<bool>;
        { cbook.find(price) } -> std::same_as<typename T::const_iterator>;
        { book.find(price) } -> std::same_as<typename T::iterator>;
        { book[price] } -> std::same_as<PriceLevel&>;
        { book.erase(it) };
        book.begin()->second.orders;
        book.begin()->second.total_volume;
    };

    class Orderbook
    {
    public:
        Orderbook() = default;
        ~Orderbook() = default;

        Orderbook(const Orderbook&) = delete;
        Orderbook& operator=(const Orderbook&) = delete;
        Orderbook(Orderbook&&) = default;
        Orderbook& operator=(Orderbook&&) = default;

        /// Submit a new order to the book and return any resulting trades.
        auto add_order(const Order& incoming) -> void;

        /// Cancel an existing order by ID. Returns true if the order was found and removed.
        auto cancel_order(OrderId id) -> bool;

        auto match(PriceBook auto &counter_book, PriceBook auto &book, const Order& incoming) -> void;

        /// Return the highest bid price, or std::nullopt if no bids exist.
        [[nodiscard]] auto best_bid() const -> std::optional<Price>;

        /// Return the lowest ask price, or std::nullopt if no asks exist.
        [[nodiscard]] auto best_ask() const -> std::optional<Price>;

        /// Return the total resting quantity at a given side and price level.
        [[nodiscard]] auto volume_at(Side side, Price price) const -> Quantity;

        /// Return true if an active order with the given ID exists in the book.
        [[nodiscard]] auto contains(OrderId id) const -> bool;

        /// Return the number of active orders in the book.
        [[nodiscard]] auto size() const -> std::size_t;

        /// Return true if the book contains no active orders.
        [[nodiscard]] auto empty() const -> bool;

    private:

        std::map<Price, PriceLevel, std::greater<>> bids_;
        std::map<Price, PriceLevel, std::less<>> asks_;
        std::unordered_map<OrderId, OrderList::iterator> orders_;

        auto rest_order(PriceBook auto& book, const Order& order) -> void;
        auto cancel_from(PriceBook auto& book, OrderList::iterator order_it) -> bool;
        [[nodiscard]] static auto volume_in(const PriceBook auto& book, Price price) -> Quantity;
    };
}
