#pragma once
#include <bit>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <engine/util/macro.h>
#include <engine/util/error.h>
#include <engine/util/follower/ExpSmooth.h>
#include <engine/ui/UINode.h>
#include <engine/ui/UIContext.h>

namespace engine::ui {

// a NodeStateColor inspects the state of a node and outputs a color

// a State is identified by some unique name
// the user should provide some method to determine whether or not a state is active
// by default NodeStateColor can recognize focused, hovered, and active states

// a Rule has a set of states and a color
// it indicates that if the set of states it has are all active, then the color should be its color

// a Channel is an ordered collection of rules
// it can be queried with a set of active states and respond with a color with the best rule for the current state
// note that multiple rules can be satisfied simultaneously
// rules will be tiebroken by 
// (1) a rule with more states takes precedent over a rule with less states
// (2) a rule declared first takes precedent over a rule declared later
// if there is no satisfied rule, then pure transparent color will be returned
//   (maybe this should be an error)

// it is illegal to add more than 64 states, or a rule that references an unknown state

// TODO allow rules to specify that a state should *not* be active

// TODO allow the user to insert rules arbitrarily within the list
//   so that they can better control rule tiebreaking

// TODO allow the user to specify what sort of follower to use

class NodeStateColor {
    template<typename T>
    using ExpSmooth = engine::util::ExpSmooth<T>;

    static inline constexpr glm::vec4 IDLE_COLOR = {0.2, 0.2, 0.2, 0.4};
    static inline constexpr glm::vec4 FOCUSED_TINT = {1.0, 1.0, 1.0, 0.08};
    static inline constexpr glm::vec4 HOVERED_TINT = {1.0, 1.0, 1.0, 0.16};
    static inline constexpr glm::vec4 CAPTURED_TINT = {1.0, 1.0, 1.0, 0.28};
    static inline constexpr float COLOR_HALF_LIFE = 0.015f;

public:
    struct State {
        std::string name;
        std::function<bool()> active;
    };

    struct Rule {
        std::set<std::string> states;
        glm::vec4 color;
    };

    NodeStateColor(UINode& node) :
        node(&node),
        follower(glm::vec4(0), COLOR_HALF_LIFE)
    {
        follower = ExpSmooth<glm::vec4>(resolve(), COLOR_HALF_LIFE);
        last_get_time = node.get_context().get_ui_time();
    }

    NON_COPYABLE(NodeStateColor);
    NodeStateColor(NodeStateColor&&) = default;
    NodeStateColor& operator=(NodeStateColor&&) = default;

    static NodeStateColor create_default(
        UINode& node, 
        glm::vec4 idle_color = IDLE_COLOR
    ) {
        NodeStateColor nsc(node);
        nsc.add_state({"captured",  [&]() -> bool { return node.is_captured(); }});
        nsc.add_state({"hovered",   [&]() -> bool { return node.is_hovered(); }});
        nsc.add_state({"focused",   [&]() -> bool { return node.is_focused(); }});
        nsc.add_base_rule({{}, idle_color});
        nsc.add_tint_rule({{"captured"},    CAPTURED_TINT});
        nsc.add_tint_rule({{"hovered"},     HOVERED_TINT});
        nsc.add_tint_rule({{"focused"},     FOCUSED_TINT});
        return nsc;
    }

    glm::vec4 get_color() {
        double cur_time = node->get_context().get_ui_time();
        glm::vec4 color = follower.update(resolve(), cur_time - last_get_time);
        last_get_time = cur_time;
        return color;
    }

    void add_state(State state) {
        if(state_bits.contains(state.name)) {
            engine::util::throw_error("duplicate state : \"" + state.name + "\"");
        }
        if(states.size() >= 64) {
            engine::util::throw_error("NodeStateColor supports at most 64 states");
        }
        uint64_t bit = uint64_t{1} << states.size();
        state_bits.emplace(std::move(state.name), bit);
        states.push_back(StoredState{bit, std::move(state.active)});
    }

    void add_base_rule(Rule rule) {
        base.add(store_rule(rule));
    }
    void add_tint_rule(Rule rule) {
        tint.add(store_rule(rule));
    }

private:
    struct StoredState {
        uint64_t bit;
        std::function<bool()> active;
    };

    struct StoredRule {
        uint64_t mask;
        glm::vec4 color;
    };

    struct Channel {
        std::vector<StoredRule> rules;

        void add(StoredRule rule) {
            rules.push_back(rule);
        }

        // returns the color that corresponds to the rule that matches with the provided active mask
        std::optional<glm::vec4> resolve(uint64_t active) const {
            const StoredRule* best = nullptr;
            for(const StoredRule& rule : rules) {
                if((active & rule.mask) != rule.mask) continue;
                if(best != nullptr && std::popcount(rule.mask) <= std::popcount(best->mask)) continue;
                best = &rule;
            }
            if(best == nullptr) return std::nullopt;
            return best->color;
        }
    };

    StoredRule store_rule(Rule rule) const {
        uint64_t mask = 0;
        for(const std::string& name : rule.states) {
            auto it = state_bits.find(name);
            if(it == state_bits.end()) {
                engine::util::throw_error("rule names unknown state : \"" + name + "\"");
            }
            mask |= it->second;
        }
        return StoredRule{mask, rule.color};
    }

    uint64_t active_mask() const {
        uint64_t active = 0;
        for(const StoredState& state : states) {
            if(state.active()) active |= state.bit;
        }
        return active;
    }

    // straight-alpha source-over. the renderer premultiplies at draw time
    static glm::vec4 composite(glm::vec4 base_color, glm::vec4 veil) {
        float out_a = veil.a + base_color.a * (1.0f - veil.a);
        if(out_a <= 0.0f) return glm::vec4(0);
        glm::vec3 rgb = (
            glm::vec3(veil) * veil.a +
            glm::vec3(base_color) * base_color.a * (1.0f - veil.a)
        ) / out_a;
        return glm::vec4(rgb, out_a);
    }

    // base channel, then the tint veil over it when a tint rule matches
    glm::vec4 resolve() const {
        uint64_t active = active_mask();
        glm::vec4 base_color = base.resolve(active).value_or(glm::vec4(0));
        if(std::optional<glm::vec4> tint_color = tint.resolve(active)) {
            base_color = composite(base_color, *tint_color);
        }
        return base_color;
    }

    UINode* node;

    // maps a state name to the corresponding bit
    std::unordered_map<std::string, uint64_t> state_bits;

    std::vector<StoredState> states;
    Channel base;
    Channel tint;

    ExpSmooth<glm::vec4> follower;

    // last time get_color was invoked
    // this is initialized to the current UI time when this is created
    double last_get_time;
};

}
