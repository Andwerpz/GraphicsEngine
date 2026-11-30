#pragma once

#include <cassert>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <engine/util/Link.h>
#include <engine/util/Signal.h>

inline void test_link() {
    using Endpoint = engine::util::Endpoint<engine::util::Link>;
    struct LinkSide : Endpoint {
        LinkSide(int id) : id(id) {}
        void join(LinkSide& other) {
            link(other);
        }
        void on_link(engine::util::Link* link) override {
            std::cout << "LINK : " << id << " " << (uint64_t) link << std::endl;
            links.push_back(link);
        }
        void on_unlink(engine::util::Link* link) override {
            std::cout << "UNLINK : " << id << " " << (uint64_t) link << std::endl;
            unlinked += 1;
            last_peer = &get_peer(link);
        }
        int id;
        int unlinked = 0;
        Endpoint* last_peer = nullptr;
        std::vector<engine::util::Link*> links;
    };

    // test that destroying an endpoint in a link notifies the other endpoint
    {
        auto* a = new LinkSide(1);
        auto* b = new LinkSide(2);
        a->join(*b);
        assert(a->links.size() == 1);
        delete a;
        assert(b->unlinked == 1);
        assert(b->last_peer == a);
        delete b;
    }
    {
        auto* a = new LinkSide(1);
        auto* b = new LinkSide(2);
        a->join(*b);
        delete b;
        assert(a->unlinked == 1);
        assert(a->last_peer == b);
        delete a;
    }

    // test that we can create an endpoint with multiple peers
    {
        auto* a = new LinkSide(1);
        auto* b = new LinkSide(2);
        auto* c = new LinkSide(3);
        a->join(*b);
        a->join(*c);
        delete b;
        assert(a->unlinked == 1);
        assert(a->last_peer == b);
        assert(c->unlinked == 0);
        delete a;
        assert(c->unlinked == 1);
        assert(c->last_peer == a);
        delete c;
    }

    // an endpoint cannot be linked to itself
    {
        LinkSide a(1);
        bool threw = false;
        try {
            a.join(a);
        }
        catch(const std::runtime_error&) {
            threw = true;
        }
        assert(threw);
        assert(a.links.empty());
        assert(a.unlinked == 0);
    }

    // moving a link should keep the exact same links
    {
        auto* peer = new LinkSide(2);
        auto* source = new LinkSide(1);
        source->join(*peer);
        auto* moved = new LinkSide(std::move(*source));
        delete source;
        assert(peer->unlinked == 0);
        delete peer;
        assert(moved->unlinked == 1);
        assert(moved->last_peer == peer);
        delete moved;
    }

    // move assignment should first destroy existing links before moving the links over
    {
        auto* dest = new LinkSide(1);
        auto* old_peer = new LinkSide(2);
        dest->join(*old_peer);

        auto* source = new LinkSide(3);
        auto* new_peer = new LinkSide(4);
        source->join(*new_peer);

        *dest = std::move(*source);
        assert(old_peer->unlinked == 1);
        assert(old_peer->last_peer == dest);
        delete old_peer;
        delete source;

        delete new_peer;
        assert(dest->unlinked == 1);
        assert(dest->last_peer == new_peer);
        delete dest;
    }

    // semantics of doing A = std::move(B) when A and B are linked
    // A <> B link should first get destroyed, then A gets assigned to B
    {
        auto* a = new LinkSide(1);
        auto* b = new LinkSide(2);
        auto* c = new LinkSide(3);
        a->join(*b);
        b->join(*c);

        *a = std::move(*b);
        assert(b->unlinked == 1);
        assert(b->last_peer == a);
        assert(a->unlinked == 1);
        assert(a->last_peer == a);
        delete b;

        delete c;
        assert(a->unlinked == 2);
        assert(a->last_peer == c);
        delete a;
    }

    // assigning an endpoint to itself does nothing
    {
        auto* a = new LinkSide(1);
        auto* b = new LinkSide(2);
        a->join(*b);
        *a = std::move(*a);
        assert(a->unlinked == 0);
        assert(b->unlinked == 0);
        delete a;
        assert(b->unlinked == 1);
        delete b;
    }

    std::cout << "test_link ok" << std::endl;
}

inline void test_signal() {
    // basic test
    {
        engine::util::Signal<> signal;
        int calls = 0;
        engine::util::SignalHandler handler1(signal, [&]() { calls += 1; });
        signal.invoke();
        engine::util::SignalHandler handler2(signal, [&]() { calls += 1; });
        signal.invoke();
        assert(calls == 3);
    }

    // test handlers getting destroyed
    {
        engine::util::Signal<int, std::string> signal;
        int first_n = 0;
        int second_n = 0;
        std::string first_s;
        std::string second_s;
        
        // create first handler
        engine::util::SignalHandler first(
            signal,
            [&](int n, std::string s) {
                first_n += n;
                first_s = std::move(s);
            }
        );
        signal.invoke(2, "a");
        assert(first_n == 2);
        assert(first_s == "a");

        // create second handler
        {
            engine::util::SignalHandler second(
                signal,
                [&](int n, std::string s) {
                    second_n += n;
                    second_s = std::move(s);
                }
            );

            signal.invoke(3, "b");
            assert(first_n == 5);
            assert(second_n == 3);
            assert(first_s == "b");
            assert(second_s == "b");
        }

        // second handler was destroyed, only the first handler should receive the signal
        signal.invoke(1, "c");
        assert(first_n == 6);
        assert(second_n == 3);
        assert(first_s == "c");
        assert(second_s == "b");
    }

    // test signals getting destroyed
    {
        std::unique_ptr<engine::util::SignalHandler> handler;
        {
            engine::util::Signal<int> signal;
            int val = 0;
            handler = std::make_unique<engine::util::SignalHandler>(
                signal,
                [&](int arg) { val = arg; }
            );
            signal.invoke(4);
            assert(val == 4);
        }
        handler.reset();
    }

    std::cout << "test_signal ok" << std::endl;
}