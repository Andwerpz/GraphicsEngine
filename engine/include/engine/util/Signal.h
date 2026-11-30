#pragma once
#include <functional>
#include <set>
#include <engine/util/macro.h>
#include <engine/util/error.h>
#include <engine/util/Link.h>

namespace engine::util {

class SignalHandler;

template <typename... Args>
class Signal;

namespace detail {

template <typename... Args>
class SignalLink : public Link {
    friend class Signal<Args...>;

public:
    template <typename T, typename U>
    SignalLink(T& e1, U& e2, std::function<void(Args...)> callback) :
        Link(e1, e2),
        callback(callback)
    {
        // do nothing
    }

private:
    // method to call when invoking the signal
    std::function<void(Args...)> callback;
};

} // namespace detail

// a Signal is a container for a bunch of SignalHandlers
// the owner of a Signal can invoke(), which will call the callbacks of all the bound handlers
// when a Signal dies, it notifies all of the bound handlers
template <typename... Args>
class Signal : public Endpoint<detail::SignalLink<Args...>> {
    friend class SignalHandler;
    
public:
    Signal() = default;

    // invoke the callback on all peer signal handlers
    void invoke(Args... args) {
        for(detail::SignalLink<Args...>* link : this->get_links()) {
            link->callback(args...);
        }
    }
};

// a SignalHandler is bound to a Signal for its entire lifetime
// it holds the function pointer that the Signal will call when invoked
// a SignalHandler notifies the Signal it is bound to when it is destroyed
class SignalHandler : public Endpoint<Link> {
    template<typename... Args>
    friend class Signal;

public:
    SignalHandler() {
        // do nothing
    }

    template <typename... Args, typename F>
    SignalHandler(Signal<Args...>& signal, F&& callback) {
        bind(signal, callback);
    }

    // binds this handler to the provided signal with the provided callback
    template <typename... Args>
    void bind(Signal<Args...>& signal, std::function<void(Args...)> callback) {
        link<detail::SignalLink<Args...>>(signal, callback);
    }
    template <typename... Args, typename F>
    void bind(Signal<Args...>& signal, F&& callback) {
        bind(signal, std::function<void(Args...)>(std::forward<F>(callback)));
    }
};

}