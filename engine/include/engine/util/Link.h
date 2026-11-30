#pragma once
#include <set>
#include <cassert>
#include <engine/util/macro.h>
#include <engine/util/error.h>

namespace engine::util {

// what is a link?
class Link {
    // just enough of endpoint interface for Link to use
    class EndpointBase {
        friend class Link;
    
    public:
        virtual ~EndpointBase() = default;

    private:
        virtual void add_link(Link* link) = 0;
        virtual void remove_link(Link* link) = 0;
    };

    template<typename LinkT> 
    friend class Endpoint;

protected:
    template <typename T, typename U>
    Link(T& _a, U& _b) :
        a(static_cast<EndpointBase*>(&_a)),
        b(static_cast<EndpointBase*>(&_b))
    {
        if(a == b) {
            engine::util::throw_error("endpoints connected by a link must be different");
        }
    }

    virtual ~Link() {
        // do nothing
    }

private:
    // address of Link needs to be stable since Endpoint references it
    NON_COPYABLE_NON_MOVABLE(Link);

    // gets the other endpoint of the link
    EndpointBase& get_other(const EndpointBase& e) {
        assert(&e == a || &e == b);
        return &e == a ? *b : *a;
    }

    // notifies the endpoints of this links existence
    void attach() {
        a->add_link(this);
        b->add_link(this);
    }

    // endpoint 'e' is telling the link to destroy itself
    // notify the surviving endpoint
    // 'e' is responsible for destroying the link itself
    void destroy(EndpointBase& e) {
        EndpointBase& other = get_other(e);
        other.remove_link(this);
    }
    
    // the endpoints connected by this link
    // they must be different
    EndpointBase* a = nullptr;
    EndpointBase* b = nullptr;
};

// what is an endpoint?
template <typename LinkT = Link>
class Endpoint : public Link::EndpointBase {
    static_assert(std::is_base_of_v<Link, LinkT>);
    friend class Link;

public:
    using link_type = LinkT;

    Endpoint() = default;

    // endpoint is not copyable
    // the issue is that copying an endpoint should copy all the links associated with the endpoint
    // if the user made a subclass of the link, then we need to somehow call their copy constructor
    // this would probably require some sort of 'virtual Link* clone()' method
    NON_COPYABLE(Endpoint);

    // moving an endpoint should retain the links of other
    Endpoint(Endpoint&& other) {
        links = std::move(other.links);
        for(LinkT* link : links) {
            assert(link->a == &other || link->b == &other);
            if(link->a == &other) link->a = this;
            else link->b = this;
        }
    }
    Endpoint& operator=(Endpoint&& other) {
        if(this == &other) return *this;
        destroy_links();
        links = std::move(other.links);
        for(LinkT* link : links) {
            assert(link->a == &other || link->b == &other);
            if(link->a == &other) link->a = this;
            else link->b = this;
        }
        return *this;
    }

    virtual ~Endpoint() {
        destroy_links();
    }

protected:
    // creates a new link between this and some other endpoint
    // this and other must be different
    template<typename T = LinkT, typename OtherT, typename... Args>
    void link(OtherT& other, Args&&... args) {
        // require OtherT to be some sort of Endpoint
        static_assert(std::is_base_of_v<Link::EndpointBase, OtherT>);

        // Endpoint<T> expects to only participate in links U such that U is a descendant of T
        static_assert(std::is_base_of_v<LinkT, T>);
        static_assert(std::is_base_of_v<typename OtherT::link_type, T>);

        if(static_cast<void*>(this) == static_cast<void*>(&other)) {
            engine::util::throw_error("cannot create endpoint self-link");
        }
        T* link = new T(*this, other, std::forward<Args>(args)...);
        link->attach();
    }

    const std::set<LinkT*>& get_links() {
        return links;
    }

    // gets the other endpoint on the provided link
    Endpoint& get_peer(LinkT* link) {
        if(!links.contains(link)) {
            engine::util::throw_error("endpoint is not member of provided link");
        }
        return dynamic_cast<Endpoint&>(dynamic_cast<Link*>(link)->get_other(*this));
    }

    // handler for subclass to do something when link gets created
    virtual void on_link(LinkT* link) {}

    // handler for subclass to do something when an endpoint we are linked to dies
    // for this call, the link and other endpoint should still be alive
    //   they will get deleted right afterwards
    virtual void on_unlink(LinkT* link) {}

private:
    // called when a link containing this as an endpoint gets attached
    void add_link(Link* link) override {
        LinkT* typed_link = static_cast<LinkT*>(link);
        links.insert(typed_link);
        on_link(typed_link);
    }

    // called when a link containing this as an endpoint gets destroyed
    //   and this endpoint is not the one destroying the link
    void remove_link(Link* link) override {
        LinkT* typed_link = static_cast<LinkT*>(link);
        assert(links.contains(typed_link));
        on_unlink(typed_link);
        links.erase(typed_link);
    }

    // destroys all links that this endpoint is participating in
    void destroy_links() {
        for(LinkT* link : links) {
            link->destroy(*this);
            delete link;
        }
        links.clear();
    }

    // set of alive links that this endpoint is partcipating in
    std::set<LinkT*> links;
};

}
