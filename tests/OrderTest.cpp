#include "Menu/Menu.h"
#include "Order/Cart.h"
#include "Order/OrderCode.h"
#include "Order/OrderHistory.h"
#include "Order/OrderSession.h"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

const MenuItem kRice{"A1", "Rice", "Rice", 35, false, {}};
const MenuItem kSoup{"B1", "Soup", "Soup", 25, false, {}};
const MenuItem kSoldOut{"A3", "Rice", "Pork Chop", 50, true, {}};

TEST(OrderCodeTest, ParsesTheReadmeExampleAndPreservesNotePunctuation) {
    const auto parsed = parseOrderCode("A1x2 B1 #no cilantro, extra soup C2*3");
    EXPECT_TRUE(parsed.errors.empty());
    ASSERT_EQ(parsed.requests.size(), 3u);
    EXPECT_EQ(parsed.requests[0].code, "A1");
    EXPECT_EQ(parsed.requests[0].quantity, 2);
    EXPECT_TRUE(parsed.requests[0].note.empty());
    EXPECT_EQ(parsed.requests[1].code, "B1");
    EXPECT_EQ(parsed.requests[1].quantity, 1);
    EXPECT_EQ(parsed.requests[1].note, "no cilantro, extra soup");
    EXPECT_EQ(parsed.requests[2].code, "C2");
    EXPECT_EQ(parsed.requests[2].quantity, 3);
    EXPECT_TRUE(parsed.requests[2].note.empty());
}

TEST(OrderCodeTest, AcceptsCommaSeparatorsAndCaseInsensitiveCodesAndQuantityMarkers) {
    const auto commaSeparated = parseOrderCode("A1,B1");
    EXPECT_TRUE(commaSeparated.errors.empty());
    ASSERT_EQ(commaSeparated.requests.size(), 2u);
    EXPECT_EQ(commaSeparated.requests[0].code, "A1");
    EXPECT_EQ(commaSeparated.requests[0].quantity, 1);
    EXPECT_EQ(commaSeparated.requests[1].code, "B1");
    EXPECT_EQ(commaSeparated.requests[1].quantity, 1);

    const auto mixedCase = parseOrderCode("a1X2 B1x99");
    EXPECT_TRUE(mixedCase.errors.empty());
    ASSERT_EQ(mixedCase.requests.size(), 2u);
    EXPECT_EQ(mixedCase.requests[0].code, "A1");
    EXPECT_EQ(mixedCase.requests[0].quantity, 2);
    EXPECT_EQ(mixedCase.requests[1].code, "B1");
    EXPECT_EQ(mixedCase.requests[1].quantity, 99);
}

TEST(OrderCodeTest, RejectsMissingZeroAndTooLargeQuantities) {
    for (const char* token : {"A1x", "A1x0", "C2*100"}) {
        SCOPED_TRACE(token);
        const auto parsed = parseOrderCode(token);
        EXPECT_TRUE(parsed.requests.empty());
        ASSERT_EQ(parsed.errors.size(), 1u);
        EXPECT_EQ(parsed.errors[0].token, token);
        EXPECT_EQ(parsed.errors[0].message, "Quantity must be a number 1-99");
    }
}

TEST(OrderCodeTest, RejectsWordsThatAreNotItemCodes) {
    const auto parsed = parseOrderCode("hello");
    EXPECT_TRUE(parsed.requests.empty());
    ASSERT_EQ(parsed.errors.size(), 1u);
    EXPECT_EQ(parsed.errors[0].token, "hello");
    EXPECT_EQ(parsed.errors[0].message, "Not an item code");
}

TEST(OrderCodeTest, ReportsEmptyNotesAndNotesBeforeAnyItem) {
    const auto bare = parseOrderCode("#");
    EXPECT_TRUE(bare.requests.empty());
    ASSERT_EQ(bare.errors.size(), 1u);
    EXPECT_EQ(bare.errors[0].token, "#");
    EXPECT_EQ(bare.errors[0].message, "Write the note after #, like #no ice");

    const auto leading = parseOrderCode("#no ice A1");
    ASSERT_EQ(leading.errors.size(), 1u);
    EXPECT_EQ(leading.errors[0].token, "#no");
    EXPECT_EQ(leading.errors[0].message, "A note must come after an item, like A1 #no ice");
    ASSERT_EQ(leading.requests.size(), 1u);
    EXPECT_EQ(leading.requests[0].code, "A1");
    EXPECT_TRUE(leading.requests[0].note.empty());
}

TEST(OrderCodeTest, JoinsSeparateNotesOnTheSameItemWithASemicolon) {
    const auto parsed = parseOrderCode("A1 #no ice #less sugar");
    EXPECT_TRUE(parsed.errors.empty());
    ASSERT_EQ(parsed.requests.size(), 1u);
    EXPECT_EQ(parsed.requests[0].code, "A1");
    EXPECT_EQ(parsed.requests[0].note, "no ice; less sugar");

    const auto withNextItem = parseOrderCode("A1 #no ice, please #less sugar B1 #hot");
    EXPECT_TRUE(withNextItem.errors.empty());
    ASSERT_EQ(withNextItem.requests.size(), 2u);
    EXPECT_EQ(withNextItem.requests[0].note, "no ice, please; less sugar");
    EXPECT_EQ(withNextItem.requests[1].code, "B1");
    EXPECT_EQ(withNextItem.requests[1].note, "hot");
}

TEST(OrderCodeTest, GivesNoSuggestionForAnUnknownCode) {
    const Menu menu({kRice, kSoup});
    EXPECT_FALSE(suggestItemCode(menu, "A9").has_value());
}

TEST(CartTest, MergesMatchingCodesAndNotesAndSeparatesDifferentNotes) {
    Cart cart;
    cart.add(kRice, 2, "no cilantro");
    cart.add(kRice, 1, "extra soup");
    cart.add(kRice, 3, "no cilantro");
    cart.add(kSoup, 1, "no cilantro");

    ASSERT_EQ(cart.lines().size(), 3u);
    EXPECT_EQ(cart.lines()[0].code, "A1");
    EXPECT_EQ(cart.lines()[0].name, "Rice");
    EXPECT_EQ(cart.lines()[0].unitPrice, 35);
    EXPECT_EQ(cart.lines()[0].quantity, 5);
    EXPECT_EQ(cart.lines()[0].note, "no cilantro");
    EXPECT_EQ(cart.lines()[0].subtotal(), 175);
    EXPECT_EQ(cart.lines()[1].code, "A1");
    EXPECT_EQ(cart.lines()[1].quantity, 1);
    EXPECT_EQ(cart.lines()[1].note, "extra soup");
    EXPECT_EQ(cart.lines()[2].code, "B1");
    EXPECT_EQ(cart.itemCount(), 7);
    EXPECT_EQ(cart.total(), 235);
}

TEST(CartTest, UndoesAddsNewestFirstIncludingAMergeIntoAnEarlierLine) {
    Cart cart;
    cart.add(kRice, 2, "no cilantro");
    cart.add(kSoup, 1);
    cart.add(kRice, 3, "no cilantro");

    ASSERT_TRUE(cart.undo());
    ASSERT_EQ(cart.lines().size(), 2u);
    EXPECT_EQ(cart.lines()[0].quantity, 2);
    EXPECT_EQ(cart.lines()[1].code, "B1");
    EXPECT_EQ(cart.total(), 95);

    ASSERT_TRUE(cart.undo());
    ASSERT_EQ(cart.lines().size(), 1u);
    EXPECT_EQ(cart.lines()[0].code, "A1");
    EXPECT_EQ(cart.itemCount(), 2);
    ASSERT_TRUE(cart.undo());
    EXPECT_TRUE(cart.empty());
    EXPECT_FALSE(cart.undo());
}

TEST(CartTest, RejectsUnavailableItemsAndInvalidQuantitiesWithoutChangingCart) {
    Cart cart;
    cart.add(kRice, 98, "no cilantro");

    EXPECT_THROW(cart.add(kSoldOut, 1), std::invalid_argument);
    EXPECT_THROW(cart.add(kSoup, 100), std::invalid_argument);
    EXPECT_THROW(cart.add(kSoup, 0), std::invalid_argument);
    EXPECT_THROW(cart.add(kRice, 2, "no cilantro"), std::invalid_argument);
    ASSERT_EQ(cart.lines().size(), 1u);
    EXPECT_EQ(cart.lines()[0].code, "A1");
    EXPECT_EQ(cart.lines()[0].note, "no cilantro");
    EXPECT_EQ(cart.lines()[0].quantity, 98);
    EXPECT_EQ(cart.itemCount(), 98);
    EXPECT_EQ(cart.total(), 3430);
    EXPECT_TRUE(cart.undo());
    EXPECT_TRUE(cart.empty());
    EXPECT_FALSE(cart.undo());
}

TEST(OrderSessionTest, NumbersSuccessfulOrdersAcrossReopensAndClearsTheCart) {
    const Menu menu({kRice, kSoup});
    OrderSession session;
    session.open({101, "A", 20, 42}, menu);
    EXPECT_THROW(session.placeOrder(), std::logic_error);

    session.cart().add(kRice, 2);
    EXPECT_EQ(session.placeOrder(), 1);
    EXPECT_TRUE(session.cart().empty());
    EXPECT_FALSE(session.cart().undo());
    EXPECT_TRUE(session.isOpen());
    EXPECT_THROW(session.placeOrder(), std::logic_error);

    session.close();
    session.open({102, "B", 30, 45}, menu);
    session.cart().add(kSoup, 1);
    EXPECT_EQ(session.placeOrder(), 2);
    EXPECT_TRUE(session.cart().empty());
}

TEST(OrderHistoryTest, FormatsSixCharCodesAndFindsOrdersNewestFirst) {
    EXPECT_EQ(makeOrderCode(101, 1), "101A01");
    EXPECT_EQ(makeOrderCode(107, 10), "107A10");
    EXPECT_EQ(makeOrderCode(115, 99), "115A99");
    EXPECT_EQ(makeOrderCode(101, 100), "101B01");
    EXPECT_THROW(makeOrderCode(101, 0), std::invalid_argument);

    OrderHistory history;
    EXPECT_TRUE(history.empty());
    EXPECT_EQ(history.findByCode("101A01"), nullptr);

    history.add({1, makeOrderCode(101, 1), {101, "Alpha", 20, 42}, {{"A1", "Rice", 35, 2, "hot", "Rice"}}, 70});
    history.add({2, makeOrderCode(102, 2), {102, "Beta", 30, 45}, {{"B1", "Soup", 25, 1, "", "Soup"}}, 25});

    EXPECT_EQ(history.size(), 2u);
    EXPECT_EQ(history.newest().code, "102A02");
    const auto ordered = history.newestFirst();
    ASSERT_EQ(ordered.size(), 2u);
    EXPECT_EQ(ordered[0].code, "102A02");
    EXPECT_EQ(ordered[1].code, "101A01");
    EXPECT_EQ(ordered[1].itemCount(), 2);

    const auto* first = history.findByCode("101a01");
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->restaurant.name, "Alpha");
    EXPECT_EQ(first->total, 70);
    EXPECT_EQ(history.findByCode("999Z99"), nullptr);
}

}  // namespace
