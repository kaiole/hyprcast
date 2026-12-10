#include "hyprcast/session/session.hpp"

#include "hyprcast/log/log_sink.hpp"
#include "hyprcast/protocol/key_event.hpp"
#include "hyprcast/protocol/key_state.hpp"
#include "hyprcast/protocol/keyboard_id.hpp"
#include "hyprcast/protocol/keyboard_snapshot.hpp"
#include "hyprcast/protocol/modifier_state.hpp"
#include "hyprcast/protocol/registry_snapshot.hpp"
#include "hyprcast/protocol/repeat_info.hpp"
#include "hyprcast/test_support/event_loop.hpp"
#include "hyprcast/test_support/recording_log.hpp"
#include "hyprcast/test_support/socket_client.hpp"
#include "hyprcast/test_support/temp_dir.hpp"
#include "hyprcast/wire/messages.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

using namespace hyprcast;
using test_support::socket_client;

using line_list = std::vector<std::string>;

keyboard_snapshot keyboard(keyboard_id id, const std::string& name) {
    return {
        .id = id,
        .name = name,
        .modifiers = {.depressed = 1, .latched = 0, .locked = 2, .group = 0},
        .keymap = "xkb_keymap { " + name + " };",
        .repeat_info = {.rate = 25, .delay = 600},
    };
}

constexpr key_event press_a {
    .time_ms = 100,
    .keycode = 30,
    .state = key_state::pressed,
};
constexpr key_event release_a {
    .time_ms = 180,
    .keycode = 30,
    .state = key_state::released,
};

// Runs a real session on a real event loop and socket, in a directory of its
// own. `keyboards` is what the keyboard source reports when asked, and
// `locked` what the session is told about the session lock. Expected lines
// come from the wire encoder, whose format the wire tests pin.
class SessionTest : public testing::Test {
protected:
    [[nodiscard]] std::filesystem::path sock_path() const {
        return dir.path() / "events.sock";
    }

    // Connects and waits for the first line, which the session sends as soon
    // as it has accepted the client.
    [[nodiscard]] socket_client connect() {
        socket_client client {sock_path()};
        EXPECT_TRUE(wait([&] { return !client.lines().empty(); }))
            << "the session did not accept the connection";
        return client;
    }

    [[nodiscard]] bool wait(const std::function<bool()>& done) {
        return loop.run_until(done);
    }

    // Compares everything the client received with the hello that opens every
    // connection followed by `following`, once that many lines have arrived.
    void expect_lines(socket_client& client, const line_list& following) {
        line_list expected {wire::hello_message()};
        expected.append_range(following);
        EXPECT_TRUE(wait([&] {
            return client.lines().size() >= expected.size();
        })) << "the client received "
            << client.lines().size() << " of " << expected.size() << " lines";
        EXPECT_EQ(client.lines(), expected);
    }

    // Sends a command and waits for the echo that answers it, so that what
    // the test does next happens after the session has handled the command.
    void send_command(socket_client& client,
                      const std::string& command,
                      bool paused_afterwards) {
        const auto echo = wire::casting_state_message(paused_afterwards);
        const auto lines_before = client.lines().size();
        client.send(command + "\n");
        ASSERT_TRUE(wait([&] {
            const auto lines = client.lines();
            return std::ranges::contains(lines | std::views::drop(lines_before),
                                         echo);
        })) << "no answer to "
            << command;
        EXPECT_EQ(under_test.paused(), paused_afterwards);
    }

    test_support::temp_dir dir;
    test_support::recording_log log;
    registry_snapshot keyboards;
    bool locked = false;
    std::function<void()> on_snapshot;
    int snapshots_taken = 0;
    // The loop outlives the session, which registers with it.
    test_support::event_loop loop;
    session under_test {
        loop.get(),
        dir.path(),
        log,
        [this] {
            ++snapshots_taken;
            if (on_snapshot) {
                on_snapshot();
            }
            return keyboards;
        },
        [this] { return locked; },
    };
};

TEST_F(SessionTest, StartsPausedWithoutAskingForKeyboards) {
    EXPECT_TRUE(under_test.paused());
    EXPECT_EQ(snapshots_taken, 0);
    EXPECT_TRUE(std::filesystem::is_socket(sock_path()));
}

// The overlay hangs up on a plugin whose first line is anything else.
TEST_F(SessionTest, OpensEveryConnectionWithTheProtocolVersion) {
    auto first = connect();
    auto lines = first.lines();
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines.front(), wire::hello_message());

    // A client that replaces the first one is greeted as well.
    auto second = connect();
    lines = second.lines();
    ASSERT_FALSE(lines.empty());
    EXPECT_EQ(lines.front(), wire::hello_message());
}

// A keyboard snapshot carries modifier state, so a paused client gets none.
TEST_F(SessionTest, TellsANewClientOnlyTheState) {
    keyboards = {keyboard(1, "first"), keyboard(2, "second")};

    auto client = connect();
    send_command(client, "disable", true);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(true),
                 });
    EXPECT_EQ(snapshots_taken, 0);
}

TEST_F(SessionTest, SendsNothingDerivedFromInputWhilePaused) {
    auto client = connect();

    under_test.on_subscribe(keyboard(1, "first"));
    under_test.on_key_event(1, press_a);
    under_test.on_modifiers_event(1, {.depressed = 1});
    under_test.on_keymap_event(1, "xkb_keymap { new };");
    under_test.on_repeat_info_event(1, {.rate = 40, .delay = 250});
    under_test.on_unsubscribe(1);
    // Anything sent above would arrive before the answer to this.
    send_command(client, "disable", true);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(true),
                 });
}

TEST_F(SessionTest, EnableAnnouncesEveryKeyboard) {
    keyboards = {keyboard(1, "first"), keyboard(2, "second")};
    auto client = connect();

    send_command(client, "enable", false);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::subscribe_message(keyboard(2, "second")),
                 });
    EXPECT_EQ(snapshots_taken, 1);
}

// Pausing withdraws the keyboards, so the client holds no state across the
// gap, and the next enable describes them as they are then.
TEST_F(SessionTest, EveryEnableSendsAFreshSnapshot) {
    keyboards = {keyboard(1, "first"), keyboard(2, "second")};
    auto client = connect();
    send_command(client, "enable", false);

    send_command(client, "disable", true);
    auto second = keyboard(2, "second");
    second.modifiers.depressed = 4;
    keyboards = {second, keyboard(3, "third")};
    send_command(client, "enable", false);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::subscribe_message(keyboard(2, "second")),
                     wire::casting_state_message(true),
                     wire::unsubscribe_message(1),
                     wire::unsubscribe_message(2),
                     wire::casting_state_message(false),
                     wire::subscribe_message(second),
                     wire::subscribe_message(keyboard(3, "third")),
                 });
    EXPECT_EQ(snapshots_taken, 2);
}

// A release names the key as surely as its press does.
TEST_F(SessionTest, DropsTheReleaseOfAKeyPressedWhilePaused) {
    auto client = connect();

    under_test.on_key_event(1, press_a);
    send_command(client, "enable", false);
    under_test.on_key_event(2, press_a);
    under_test.on_key_event(1, release_a);
    under_test.on_key_event(2, release_a);

    // Only the other keyboard's key was pressed after `enable`.
    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(2, press_a),
                     wire::key_message(2, release_a),
                 });
}

TEST_F(SessionTest, DropsTheReleaseOfAKeyPressedWhileLocked) {
    auto client = connect();
    send_command(client, "enable", false);
    locked = true;
    under_test.on_key_event(1, press_a);

    locked = false;
    under_test.on_key_event(1, release_a);
    under_test.on_key_event(1, press_a);
    under_test.on_key_event(1, release_a);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(1, press_a),
                     wire::key_message(1, release_a),
                 });
}

// The client forgets a key when its keyboard is withdrawn, so the release
// that follows a gap has nothing to end.
TEST_F(SessionTest, DropsTheReleaseOfAKeyHeldAcrossAGap) {
    auto client = connect();
    send_command(client, "enable", false);
    under_test.on_key_event(1, press_a);

    send_command(client, "disable", true);
    send_command(client, "enable", false);
    under_test.on_key_event(1, release_a);
    send_command(client, "disable", true);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(1, press_a),
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::casting_state_message(true),
                 });
}

// The press went to the client before, so the release would tell the next
// one of a key it was never shown.
TEST_F(SessionTest, DropsTheReleaseOfAKeyHeldWhenTheClientWasReplaced) {
    auto first = connect();
    send_command(first, "enable", false);
    under_test.on_key_event(1, press_a);
    expect_lines(first,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(1, press_a),
                 });

    auto second = connect();
    send_command(second, "enable", false);
    under_test.on_key_event(1, release_a);
    // Anything sent above would arrive before the answer to this.
    send_command(second, "disable", true);

    expect_lines(second,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::casting_state_message(true),
                 });
}

TEST_F(SessionTest, SendsKeyEventsAfterEnable) {
    auto client = connect();
    send_command(client, "enable", false);

    under_test.on_key_event(1, press_a);
    under_test.on_key_event(2, press_a);
    under_test.on_key_event(1, release_a);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(1, press_a),
                     wire::key_message(2, press_a),
                     wire::key_message(1, release_a),
                 });
}

TEST_F(SessionTest, DisablePausesAgain) {
    auto client = connect();
    send_command(client, "enable", false);

    send_command(client, "disable", true);
    under_test.on_key_event(1, press_a);
    send_command(client, "enable", false);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                 });
}

TEST_F(SessionTest, AnswersEveryCommandEvenWithoutAChange) {
    keyboards = {keyboard(1, "first")};
    auto client = connect();

    client.send("disable\nenable\nenable\n");

    // The keyboards are announced once, not with every answer.
    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::casting_state_message(false),
                 });
    EXPECT_FALSE(under_test.paused());
}

// Capture is the client's to turn on: nothing on the compositor side can.
template <typename Session>
concept can_be_unpaused_directly =
    requires(Session& target) { target.set_paused(false); };

TEST_F(SessionTest, OnlyAClientCommandUnpauses) {
    EXPECT_FALSE(can_be_unpaused_directly<session>);
}

TEST_F(SessionTest, PausesWhenTheClientLeaves) {
    auto first = connect();
    send_command(first, "enable", false);

    first.close();
    EXPECT_TRUE(wait([&] { return under_test.paused(); }));

    // The next client starts paused and has to ask again.
    auto second = connect();
    under_test.on_key_event(1, press_a);
    send_command(second, "enable", false);
    under_test.on_key_event(2, press_a);

    expect_lines(second,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(2, press_a),
                 });
}

TEST_F(SessionTest, PausesWhenANewClientReplacesTheCurrentOne) {
    auto first = connect();
    send_command(first, "enable", false);

    auto second = connect();

    EXPECT_TRUE(under_test.paused());
    EXPECT_TRUE(wait([&] { return first.closed(); }));
    under_test.on_key_event(1, press_a);
    send_command(second, "enable", false);

    expect_lines(second,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                 });
}

TEST_F(SessionTest, PausesWhenTheClientIsDisconnected) {
    auto client = connect();
    send_command(client, "enable", false);

    under_test.disconnect_client();

    EXPECT_TRUE(under_test.paused());
    EXPECT_TRUE(wait([&] { return client.closed(); }));
}

TEST_F(SessionTest, ForwardsKeyboardsComingAndGoingAfterEnable) {
    keyboards = {keyboard(1, "first")};
    auto client = connect();
    send_command(client, "enable", false);

    under_test.on_subscribe(keyboard(2, "second"));
    under_test.on_unsubscribe(1);
    send_command(client, "disable", true);

    // Pausing withdraws only what the client still knows about.
    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::subscribe_message(keyboard(2, "second")),
                     wire::unsubscribe_message(1),
                     wire::casting_state_message(true),
                     wire::unsubscribe_message(2),
                 });
}

TEST_F(SessionTest, ForwardsKeyboardStateChangesAfterEnable) {
    auto client = connect();
    send_command(client, "enable", false);
    const modifier_state modifiers {
        .depressed = 4,
        .latched = 0,
        .locked = 2,
        .group = 1,
    };
    const repeat_info repeat {.rate = 40, .delay = 250};

    under_test.on_modifiers_event(1, modifiers);
    under_test.on_keymap_event(1, "xkb_keymap { new };");
    under_test.on_repeat_info_event(1, repeat);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::modifiers_message(1, modifiers),
                     wire::keymap_message(1, "xkb_keymap { new };"),
                     wire::repeat_info_message(1, repeat),
                 });
}

// The first report after the lock withdraws the keyboards, which ends what
// the client holds: pressed keys, modifiers and the repeats it synthesizes.
TEST_F(SessionTest, SendsNothingDerivedFromInputWhileLocked) {
    keyboards = {keyboard(1, "first")};
    auto client = connect();
    send_command(client, "enable", false);

    locked = true;
    under_test.on_key_event(1, press_a);
    under_test.on_modifiers_event(1, {.depressed = 1});
    under_test.on_keymap_event(1, "xkb_keymap { new };");
    under_test.on_repeat_info_event(1, {.rate = 40, .delay = 250});
    under_test.on_key_event(1, release_a);
    // Anything sent above would arrive before the answer to this.
    send_command(client, "enable", false);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::unsubscribe_message(1),
                     wire::casting_state_message(false),
                 });
    EXPECT_EQ(snapshots_taken, 1);
}

TEST_F(SessionTest, EnableWhileLockedAnnouncesNoKeyboards) {
    keyboards = {keyboard(1, "first")};
    locked = true;
    auto client = connect();

    send_command(client, "enable", false);
    under_test.on_subscribe(keyboard(2, "second"));
    send_command(client, "enable", false);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::casting_state_message(false),
                 });
    EXPECT_EQ(snapshots_taken, 0);
}

// Modifiers may have changed behind the lock, so the client starts again
// from a snapshot rather than from what it knew before.
TEST_F(SessionTest, ResumesWithAFreshSnapshotAfterUnlock) {
    keyboards = {keyboard(1, "first")};
    auto client = connect();
    send_command(client, "enable", false);
    locked = true;
    under_test.on_modifiers_event(1, {.depressed = 4});

    locked = false;
    auto first = keyboard(1, "first");
    first.modifiers.depressed = 4;
    keyboards = {first};
    under_test.on_key_event(1, press_a);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::unsubscribe_message(1),
                     wire::subscribe_message(first),
                     wire::key_message(1, press_a),
                 });
}

TEST_F(SessionTest, AnnouncesAKeyboardOnceWhenItAppearsAsInputResumes) {
    locked = true;
    auto client = connect();
    send_command(client, "enable", false);

    // The keyboard source lists a keyboard before it reports it.
    locked = false;
    keyboards = {keyboard(1, "first"), keyboard(2, "second")};
    under_test.on_subscribe(keyboard(2, "second"));

    under_test.on_unsubscribe(2);
    send_command(client, "disable", true);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::subscribe_message(keyboard(1, "first")),
                     wire::subscribe_message(keyboard(2, "second")),
                     wire::unsubscribe_message(2),
                     wire::casting_state_message(true),
                     wire::unsubscribe_message(1),
                 });
}

TEST_F(SessionTest, DropsEverythingWhileNoClientIsConnected) {
    under_test.on_subscribe(keyboard(1, "first"));
    under_test.on_key_event(1, press_a);
    under_test.on_unsubscribe(1);

    auto client = connect();
    send_command(client, "enable", false);
    under_test.on_key_event(2, press_a);

    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(2, press_a),
                 });
}

TEST_F(SessionTest, DisconnectsAClientWhoseKeyboardsCannotBeListed) {
    on_snapshot = [] { throw std::runtime_error("no keyboards today"); };
    auto failed = connect();

    failed.send("enable\n");

    EXPECT_TRUE(wait([&] { return failed.closed(); }));
    EXPECT_TRUE(under_test.paused());
    EXPECT_TRUE(log.contains(log_level::error, "no keyboards today"));

    // The session itself carries on with the next client.
    on_snapshot = nullptr;
    auto client = connect();
    send_command(client, "enable", false);
}

// A name that is not UTF-8 cannot be encoded. The client is told about all
// of the keyboards or about none.
TEST_F(SessionTest, DisconnectsAClientWhenAKeyboardCannotBeEncoded) {
    keyboards = {keyboard(1, "first"), keyboard(2, "\xff")};
    auto client = connect();

    client.send("enable\n");

    EXPECT_TRUE(wait([&] { return client.closed(); }));
    EXPECT_TRUE(under_test.paused());
    EXPECT_EQ(client.lines(),
              (line_list {
                  wire::hello_message(),
                  wire::casting_state_message(true),
                  wire::casting_state_message(false),
              }));
}

// For a keyboard that appears later, the caller decides what an unencodable
// one means for the client; the session keeps running and never withdraws a
// keyboard it did not announce.
TEST_F(SessionTest, ReportsAnUnencodableMessageToTheCaller) {
    auto client = connect();
    send_command(client, "enable", false);

    EXPECT_THROW(under_test.on_subscribe(keyboard(1, "\xff")),
                 std::invalid_argument);

    under_test.on_unsubscribe(1);
    under_test.on_key_event(2, press_a);
    expect_lines(client,
                 {
                     wire::casting_state_message(true),
                     wire::casting_state_message(false),
                     wire::key_message(2, press_a),
                 });
}

TEST_F(SessionTest, ShutdownDropsTheClientAndPauses) {
    auto client = connect();
    send_command(client, "enable", false);

    under_test.shutdown();

    EXPECT_TRUE(under_test.paused());
    EXPECT_TRUE(wait([&] { return client.closed(); }));
    EXPECT_THROW(socket_client {sock_path()}, std::system_error);
    EXPECT_NO_THROW(under_test.on_key_event(1, press_a));
}

} // namespace
