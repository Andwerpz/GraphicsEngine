#pragma once
#include <string>

#include <glm/glm.hpp>
#include <engine/util/macro.h>
#include <engine/util/Link.h>

#include <engine/asset/Image.h>

#include <engine/graphics/Texture.h>

#include <engine/ui/UINode.h>
#include <engine/ui/widget/ScrollContainer.h>
#include <engine/ui/node/Container.h>
#include <engine/ui/node/Label.h>
#include <engine/ui/node/Button.h>
#include <engine/ui/widget/TextButton.h>
#include <engine/ui/widget/TextField.h>

namespace engine::editor {

// an inspector Widget is something that holds a reference to a value owned externally
// the widget is meant to make it convenient to view and/or modify the held value
// an Inspector is a container to hold a bunch of such widgets

// in order to track the lifetime of these externally held values, a Lifetime struct is used
// we associate a value to some Lifetime, and when the associated lifetime gets destroyed, we assume
//   that the value also is destroyed, disabling any widgets holding the value
// it is up to the user to guarantee that values are never destroyed before their associated Lifetime

// widgets are organized into a tree structure, an internal node is a 'Group' and a leaf is a 'Widget'
// a widget's name specifies where it is within the tree. for example, 'light.exposure' indicates a Widget
//   named 'exposure' with parent Group 'light'
// the 'name' of a node is just the name of the last path segment required to get to the node from the root
// the 'full name' of a node is the concatenated name starting from the root and including the '.'s

// nodes can be 'visible' or not 'visible'
// when a node is not visible, the tree is rendered as if the node and its subtree does not exist

class Inspector : public engine::ui::UINode, public engine::util::SignalHandler {
    using UINode = engine::ui::UINode;
    using UIRenderer = engine::ui::UIRenderer;
    using UIContext = engine::ui::UIContext;
    using ScrollContainer = engine::ui::ScrollContainer;
    using Label = engine::ui::Label;
    using Container = engine::ui::Container;
    using Button = engine::ui::Button;
    using TextButton = engine::ui::TextButton;
    using TextField = engine::ui::TextField;
    using Image = engine::asset::Image;

    static inline constexpr uint32_t PADDING = 4;
    static inline constexpr uint32_t ROW_HEIGHT = 20;

private:
    // a Node represents one node in the inspector widget tree  
    class Node {
    public:
        Node(
            Inspector& inspector
        ) : inspector(inspector)
        {
            // do nothing
        }

        // should recompute the UI layout of all nodes in this subtree
        virtual void relayout() = 0;

        Inspector& get_inspector() const {
            return inspector;
        }
        const std::string& get_name() const {
            return name;
        }
        const std::string& get_path() const {
            return path;
        }
        uint32_t get_height() const {
            return height;
        }
        bool is_visible() const {
            return visible;
        }
    
    protected:
        // makes the given node a child of this node, referred to by name
        Node& add_child(Node& child, std::string name) {
            assert(child.parent == std::nullopt);
            if(children.contains(name)) {
                engine::util::throw_error("node already has child with name : " + name);
            }
            children.emplace(name, &child);
            child.name = name;
            child.path = path.empty() ? name : path + "." + name;
            child.parent = this;
            child.on_added();
            return child;
        }

        // called after this node has been added to the widget tree
        virtual void on_added() {}

        // the owning inspector
        Inspector& inspector;

        // nullopt if this is the root node
        std::optional<Node*> parent;

        // non-owning map from name -> child node
        std::map<std::string, Node*> children;

        // name used by parent to refer to this node
        std::string name = "";

        // full path from the root to this node
        std::string path = "";

        // how tall is this node
        uint32_t height = ROW_HEIGHT;

        // should this node be included in the tree?
        // if false, the tree should behave as if this node doesn't exist
        bool visible = true;
    };

    // an internal node in the widget tree
    class Group;

public:
    // a leaf node in the widget tree
    // Widget<void> has a name and a lifetime. Widget<T> also references a value
    template<typename T = void>
    class Widget;

    template<typename T> class SliderWidget;
    template<typename T> class DragWidget;
    template<typename T> class WatchWidget;
    class TextWidget;
    class ToggleWidget;
    template<glm::length_t L> class ColorWidget;
    class ButtonWidget;
    class TextureWidget;

    // tracks the lifetime of a value given to a widget
    using Lifetime = engine::util::Endpoint<>;

    Inspector(UIContext& context);

    // adds a widget to this inspector and returns it
    template <typename W, typename... Args>
    W& add_widget(
        std::string name,
        Args&&... args
    );

    // a value you can drag horizontally
    // min/max give the lower and upper bound the value can take
    template<typename T>
    SliderWidget<T>& slider(
        std::string name,
        Lifetime& lifetime,
        T& value,
        T min, T max
    );
    template<glm::length_t L, typename T, glm::qualifier Q>
    void slider(
        std::string name,
        Lifetime& lifetime,
        glm::vec<L, T, Q>& value,
        T min, T max
    );

    // a value you can drag horizontally
    // speed indicates the change in value per pixel dragged
    template<typename T>
    DragWidget<T>& drag(
        std::string name,
        Lifetime& lifetime,
        T& value,
        float speed = 0.1f
    );
    template<glm::length_t L, typename T, glm::qualifier Q>
    void drag(
        std::string name,
        Lifetime& lifetime,
        glm::vec<L, T, Q>& value,
        float speed = 0.1f
    );

    // view-only value display
    // TODO do this but for strings as well
    template<typename T>
    WatchWidget<T>& watch(
        std::string name,
        Lifetime& lifetime,
        const T& value
    );
    template<glm::length_t L, typename T, glm::qualifier Q>
    void watch(
        std::string name,
        Lifetime& lifetime,
        const glm::vec<L, T, Q>& value
    );

    // a text field
    TextWidget& text(
        std::string name,
        Lifetime& lifetime,
        std::string& value
    );

    // a toggle button
    ToggleWidget& toggle(
        std::string name,
        Lifetime& lifetime,
        bool& value
    );

    // a button
    ButtonWidget& button(
        std::string name,
        Lifetime& lifetime
    );

    // RGB(A) color sliders
    ColorWidget<3>& color(
        std::string name,
        Lifetime& lifetime,
        glm::vec3& value
    );
    ColorWidget<4>& color(
        std::string name,
        Lifetime& lifetime,
        glm::vec4& value
    );
    
    // view-only texture display
    TextureWidget& texture(
        std::string name,
        Lifetime& lifetime,
        const engine::graphics::Texture& value
    );

private:
    // repositions all the nodes in the node tree
    void relayout();

    // used to search for widgets
    TextField& search;

    // contains the root
    ScrollContainer& scroll_container;
    
    // root node of the widget tree
    Group& root;
};

// a Group is a container that contains other nodes
class Inspector::Group : public Inspector::Node, public UINode, public engine::util::SignalHandler {
    static inline constexpr uint32_t HEADER_HEIGHT = ROW_HEIGHT;
    static inline constexpr uint32_t CHEVRON_SIZE = 12;

public:
    enum class Kind {
        Root,       // just act as a container, don't render anything
        Internal,   // render header + outline, collapsible
    };

    Group(
        Inspector& inspector,
        UIContext& context,
        Kind kind
    ) : Node(inspector),
        UINode(context),
        kind(kind),
        container(UINode::emplace_child<Container>(context)),
        widget_label_container(container.emplace_child<Container>(context)),
        widget_container(container.emplace_child<Container>(context)),
        header(UINode::emplace_child<TextButton>(context, "")),
        header_text(header.emplace_child<Label>(context, "", "engine://res/font/consolas.ttf", 12.0)),
        chevron(Image::load("engine://res/editor/chevron.png"))
    {
        switch(kind) {
        case Kind::Root:
            set_should_clip_children(true);
            container.set_anchor(glm::vec2(0), glm::vec2(1));
            container.set_margin_min(glm::vec2(PADDING, 0));
            container.set_margin_max(glm::vec2(PADDING, 0));

            widget_label_container.set_anchor(glm::vec2(0, 0), glm::vec2(0, 1));
            widget_label_container.set_should_clip(true);
            widget_container.set_anchor(glm::vec2(0), glm::vec2(1));
            widget_container.set_should_clip(true);

            header.set_fixed_dim(glm::vec2(0));
            break;
        
        case Kind::Internal:
            set_should_clip_children(true);
            container.set_anchor(glm::vec2(0), glm::vec2(1));
            container.set_margin_min(glm::vec2(PADDING, 0));
            container.set_margin_max(glm::vec2(PADDING, 0));

            widget_label_container.set_anchor(glm::vec2(0, 0), glm::vec2(0, 1));
            widget_label_container.set_should_clip(true);
            widget_container.set_anchor(glm::vec2(0), glm::vec2(1));
            widget_container.set_should_clip(true);

            header.set_anchor(glm::vec2(0, 0), glm::vec2(1, 0));
            header.set_fixed_dim(glm::vec2(0, HEADER_HEIGHT));
            bind(
                header.get_click_signal(),
                [&]() {
                    collapsed = !collapsed;
                    inspector.relayout();
                }
            );

            header_text.set_anchor(glm::vec2(0), glm::vec2(1));
            header_text.set_margin_min(glm::vec2(PADDING + CHEVRON_SIZE + PADDING, 0));
            header_text.set_margin_max(glm::vec2(PADDING, 0));
            header_text.do_vertical_centering(true);
            header_text.do_horizontal_centering(false);
            header_text.do_right_alignment(false);
            header_text.set_should_clip(true);
            break;

        default:
            engine::util::throw_error("unknown group kind");
        }
    }

    void render_content(UIRenderer& renderer) override {
        switch(kind) {
        case Kind::Root:
            break;  // do nothing

        case Kind::Internal: {
            break;  // do nothing
        }

        default:
            engine::util::throw_error("unknown group kind");
        }
    }

    void render_overlay(UIRenderer& renderer) override {
        switch(kind) {
        case Kind::Root:
            break;  // do nothing

        case Kind::Internal: {
            // outline
            renderer.draw_rect_outline(
                Rect2 {{0, 0}, get_dim()},
                glm::vec4 {0.3, 0.3, 0.3, 1.0}
            );

            // chevron
            renderer.draw_image_rect(
                /* bounds = */ Rect2 {{PADDING, PADDING}, {CHEVRON_SIZE, CHEVRON_SIZE}},
                /* image = */ chevron,
                /* uv bounds = */ {{0, 0}, {1, 1}},
                /* color = */ glm::vec4(1),
                /* quarter turns = */ collapsed ? 0 : -1
            );
            break;
        }

        default:
            engine::util::throw_error("unknown group kind");
        }
    }

    void on_added() override {
        header_text.set_text(get_name());
    }

    Group* find_group(const std::string& name) {
        if(!groups.contains(name)) return nullptr;
        return static_cast<Group*>(Node::children.at(name));
    }

    Group& add_group(
        std::string name,
        Kind kind
    ) {
        if(kind == Kind::Root) {
            engine::util::throw_error("cannot add a root group to an existing group");
        }
        assert(kind == Kind::Internal);

        Group& group = container.emplace_child<Group>(
            get_inspector(), 
            get_context(), 
            kind
        );
        group.set_anchor(glm::vec2(0, 0), glm::vec2(1, 0));

        Node::add_child(group, name);
        Group::children.emplace(name, &group);
        Group::groups.insert(name);
        return group;
    }

    template<typename T, typename... Args>
    T& add_widget(
        std::string name,
        Args&&... args
    ) {
        T& widget = widget_container.emplace_child<T>(
            get_inspector(),
            get_context(),
            std::forward<Args>(args)...
        );
        widget.set_anchor(glm::vec2(0, 0), glm::vec2(1, 0));
        Node::add_child(widget, name);
        Group::children.emplace(name, &widget);
        Group::widgets.insert(name);

        // label for widget
        Label& label = widget_label_container.emplace_child<Label>(get_context(), name);
        label.do_horizontal_centering(false);
        label.do_vertical_centering(true);
        label.do_right_alignment(false);
        label.set_should_clip(true);
        label.set_anchor(glm::vec2(0, 0), glm::vec2(1, 0));
        label.set_text(name);
        Group::widget_labels.emplace(name, &label);
        
        return widget;
    }

    void relayout() override {
        // relayout all children
        for(auto& [name, child] : Node::children) {
            child->relayout();
        }

        // this group is visible if at least one of its children is visible
        visible = false;
        for(auto& [name, child] : Node::children) {
            if(child->is_visible()) visible = true;
            if(widget_labels.contains(name)) {
                Label& label = *widget_labels.at(name);
                label.set_hidden(!child->is_visible());
            }
        }
        set_hidden(!visible);

        // compute height + child offsets
        if(collapsed) {
            // only have height for the header
            assert(kind == Kind::Internal);
            height = HEADER_HEIGHT;
        }
        else {
            height = 0;

            // adjust for header
            if(kind == Kind::Internal) {
                height += HEADER_HEIGHT;
            }

            // offsets for children
            float max_text_width = 0;
            height += PADDING;
            for(auto& [name, child] : Node::children) {
                uint32_t child_height = child->get_height();
                bool child_visible = child->is_visible();
                if(!child_visible) {
                    continue;
                }

                assert(Group::children.contains(name));
                UINode& uinode = *Group::children.at(name);
                uinode.set_offset(glm::vec2(0, height));
                uinode.set_fixed_dim(glm::vec2(0, child_height));

                if(widget_labels.contains(name)) {
                    Label& label = *widget_labels.at(name);
                    label.set_offset(glm::vec2(0, height));
                    label.set_fixed_dim(glm::vec2(0, child_height));
                    max_text_width = std::max(max_text_width, label.get_text_width());
                }

                height += child_height + PADDING;
            }
            widget_label_container.set_fixed_dim(glm::vec2(max_text_width, 0));
            widget_container.set_margin_min(glm::vec2(max_text_width + PADDING * 2.0, 0));
        }
    }

private:
    // UINodes corresponding to the children of this node
    std::map<std::string, UINode*> children;

    // set of names that correspond to groups
    std::set<std::string> groups;

    // set of names that correspond to widgets
    std::set<std::string> widgets;

    // child labels of this group keyed by name
    std::map<std::string, Label*> widget_labels;

    // what sort of container is this
    Kind kind;

    // whether or not to render the children of this group
    bool collapsed = false;

    // collapsible portion of the group
    Container& container;

    // these two containers partition the collapsible container
    Container& widget_label_container;
    Container& widget_container;

    // header button to control collapsing/expanding the group
    TextButton& header;

    // text on the header
    Label& header_text;

    // chevron to use for collapsible groups
    Image chevron;
};

template <typename W, typename... Args>
W& Inspector::add_widget(
    std::string name,
    Args&&... args
) {
    if(name.size() == 0) {
        engine::util::throw_error("name must be non-empty");
    }

    // walk to leaf
    Group* group = &root;
    for(size_t pos = name.find('.'); pos != std::string::npos; pos = name.find('.')) {
        // get next path segment
        std::string segment = name.substr(0, pos);
        name = name.substr(pos + 1);
        if(segment.size() == 0) {
            engine::util::throw_error("path segment must be non-empty");
        }

        // find group, add internal group if needed
        Group* child = group->find_group(segment);
        if(child == nullptr) {
            child = &group->add_group(segment, Group::Kind::Internal);
        }
        group = child;
    }

    // add widget
    W& widget = group->add_widget<W>(std::move(name), std::forward<Args>(args)...);
    relayout();
    return widget;
}

}