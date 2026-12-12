#include "doctest.h"

#include "ow2ds/presence_notifier.h"

using namespace ow2ds;

TEST_CASE("presence: idle until a change") {
    PresenceNotifier n;
    CHECK_FALSE(n.active());
    CHECK_FALSE(n.due(0.0, 0));
    CHECK_FALSE(n.due(100.0, 0));
}

TEST_CASE("presence: notifies at once, then repeats at the interval") {
    PresenceNotifier n;
    n.changed(10.0, 5);
    CHECK(n.active());
    CHECK(n.due(10.0, 5));
    CHECK_FALSE(n.due(10.0, 5));
    CHECK_FALSE(n.due(10.0 + PresenceNotifier::kInterval / 2, 5));
    CHECK(n.due(10.0 + PresenceNotifier::kInterval, 5));
}

TEST_CASE("presence: stops once the game answers for the new presence") {
    PresenceNotifier n;
    n.changed(0.0, 5);
    CHECK(n.due(0.0, 5));
    CHECK_FALSE(n.due(PresenceNotifier::kInterval, 6));
    CHECK_FALSE(n.active());
    CHECK_FALSE(n.due(100.0, 6));
}

TEST_CASE("presence: gives up after a bounded number of notifications") {
    PresenceNotifier n;
    n.changed(0.0, 0);
    int sent = 0;
    for (int i = 0; i < 1000; ++i)
        if (n.due(i * 0.1, 0)) ++sent;
    CHECK(sent == PresenceNotifier::kMaxNotifications);
    CHECK_FALSE(n.active());
}

TEST_CASE("presence: a new change restarts the burst") {
    PresenceNotifier n;
    n.changed(0.0, 0);
    n.due(0.0, 0);
    n.due(0.1, 1);  // acknowledged
    n.changed(5.0, 1);
    CHECK(n.due(5.0, 1));
    CHECK(n.sent() == 1);
}

TEST_CASE("presence: the first notice goes out even if the game already answered") {
    PresenceNotifier n;
    n.changed(0.0, 5);
    CHECK(n.due(0.0, 9));
    CHECK_FALSE(n.due(PresenceNotifier::kInterval, 9));
    CHECK_FALSE(n.active());
}
