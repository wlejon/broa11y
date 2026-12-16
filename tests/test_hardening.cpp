#include "broa11y/tree.h"
#include "check.h"
#include "common/text_util.h"

#include <cmath>
#include <limits>
#include <string>

int main() {
    // 1. Re-entrant listener mutating/rehashing tree & removing itself during remove_node / set_focus / reparent
    {
        broa11y::Tree tree;
        auto* root = tree.create_node_with_role(broa11y::Role::Window, 1);
        root->set_bounds({0, 0, 800, 600});
        auto* a = tree.create_node_with_role(broa11y::Role::Button, 2);
        auto* b = tree.create_node_with_role(broa11y::Role::Button, 3);
        auto* c = tree.create_node_with_role(broa11y::Role::Button, 4);
        tree.reparent_node(2, 1);
        tree.reparent_node(3, 1);
        tree.reparent_node(4, 2);

        broa11y::EventListenerId self_id = 0;
        self_id = tree.add_listener([&](const broa11y::Event& ev) {
            if (ev.type == broa11y::EventType::NodeRemoved && ev.node_id == 2) {
                // Force nodes_ rehash during remove_node(2) before nodes_.erase(it)
                for (broa11y::NodeId k = 1000; k < 1064; ++k) {
                    tree.create_node_with_role(broa11y::Role::Label, k);
                }
                tree.remove_listener(self_id);
            }
        });
        CHECK(tree.set_focus(2));
        CHECK(tree.remove_node(2));  // previously iterator-invalidation UAF
        CHECK(!tree.contains_node(2));
        CHECK(!tree.contains_node(4));
        CHECK(tree.contains_node(3));
        CHECK(b != nullptr && a != nullptr && c != nullptr);

        // Listener deletes target node during set_focus(prev -> target)
        auto* d = tree.create_node_with_role(broa11y::Role::Button, 5);
        CHECK(d != nullptr);
        CHECK(tree.set_focus(3));
        broa11y::EventListenerId focus_killer = 0;
        focus_killer = tree.add_listener([&](const broa11y::Event& ev) {
            if (ev.type == broa11y::EventType::StateChanged && ev.node_id == 3) {
                tree.remove_listener(focus_killer);
                tree.remove_node(5);
            }
        });
        CHECK(!tree.set_focus(5));  // previously UAF on new_focus
        CHECK_EQ(tree.focused_node_id(), broa11y::kInvalidNodeId);

        // Listener deletes node during reparent_node
        auto* e = tree.create_node_with_role(broa11y::Role::Button, 6);
        CHECK(e != nullptr);
        CHECK(tree.reparent_node(6, 1));
        broa11y::EventListenerId reparent_killer = 0;
        reparent_killer = tree.add_listener([&](const broa11y::Event& ev) {
            if (ev.type == broa11y::EventType::NodeRemoved && ev.node_id == 6) {
                tree.remove_listener(reparent_killer);
                tree.remove_node(6);
            }
        });
        CHECK(!tree.reparent_node(6, 3));  // previously UAF on node
    }

    // 2. Cycle rejection & deep tree traversal/hit-testing/removal
    {
        broa11y::Tree tree;
        auto* r = tree.create_node_with_role(broa11y::Role::Window, 1);
        auto* ch = tree.create_node_with_role(broa11y::Role::Panel, 2);
        auto* gc = tree.create_node_with_role(broa11y::Role::Button, 3);
        r->set_bounds({0, 0, 500, 500});
        ch->set_bounds({0, 0, 500, 500});
        gc->set_bounds({0, 0, 500, 500});
        CHECK(tree.reparent_node(2, 1));
        CHECK(tree.reparent_node(3, 2));
        // Reparenting an ancestor under a descendant must be rejected (no cycles)
        CHECK(!tree.reparent_node(1, 2));
        CHECK(!tree.reparent_node(1, 3));
        CHECK(!tree.reparent_node(2, 3));

        size_t dfs_count = 0;
        tree.for_each_dfs([&](const broa11y::Node*) {
            ++dfs_count;
            return true;
        });
        CHECK_EQ(dfs_count, 3u);

        size_t bfs_count = 0;
        tree.for_each_bfs([&](const broa11y::Node*) {
            ++bfs_count;
            return true;
        });
        CHECK_EQ(bfs_count, 3u);

        CHECK(tree.hit_test({10, 10}) == 3u);
        CHECK(tree.remove_node(1));
        CHECK_EQ(tree.node_count(), 0u);
    }

    // 3. Transaction commit with self-removing listener & dangling IDs
    {
        broa11y::Tree tree;
        tree.begin_transaction();
        tree.create_node_with_role(broa11y::Role::Window, 1);
        tree.create_node_with_role(broa11y::Role::Button, 2);
        tree.reparent_node(2, 1);
        broa11y::EventListenerId lid = 0;
        int seen = 0;
        lid = tree.add_listener([&](const broa11y::Event&) {
            ++seen;
            tree.remove_listener(lid);
        });
        tree.commit_transaction();
        CHECK_EQ(seen, 1);
        CHECK(!tree.remove_node(424242));
        CHECK(!tree.set_focus(424242));
        CHECK(!tree.reparent_node(424242, 1));
        CHECK(!tree.reparent_node(1, 424242));
        CHECK(!tree.reparent_node(1, 1));
    }

    // 4. Malformed UTF-8, empty labels, and extreme offsets in TextIndex
    {
        broa11y::text::TextIndex empty("");
        CHECK_EQ(empty.size(), 0);
        CHECK_EQ(empty.slice(-10, 100), "");
        CHECK_EQ(empty.cp_from_byte(999), 0);

        std::string bad_utf8("\xff\xfe\xc0\xaf\xed\xa0\x80\xf4\x90\x80\x80""hello\0world", 22);
        broa11y::text::TextIndex ti(bad_utf8);
        CHECK(ti.size() > 0);
        auto s = ti.slice(-5, 100000);
        CHECK(!s.empty());
        auto u16 = ti.slice_utf16(0, ti.size());
        CHECK(!u16.empty());

        broa11y::Tree tree;
        auto* n = tree.create_node_with_role(broa11y::Role::Label, 1);
        n->set_name("");
        n->set_description(bad_utf8);
        const float nan = std::numeric_limits<float>::quiet_NaN();
        n->set_bounds({nan, nan, nan, nan});
        CHECK_EQ(tree.hit_test({0, 0}), broa11y::kInvalidNodeId);
    }

    return bstest::finish("test_hardening");
}
