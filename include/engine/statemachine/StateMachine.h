#pragma once
#include <deque>
#include <exception>
#include <memory>
#include <stack>
#include <stdexcept>
#include <typeinfo>

#include "engine/core/Log.h"

// StateMachine<T> manages a stack of scenes or states.
// T must expose the Scene lifecycle (onEnter/onExit/update/render).
// Being a template means the same machine can manage engine-level states
// AND unit-level animation states — just instantiate with a different T.
//
// [x]: Implement the following methods:
//   - push(std::unique_ptr<T> state)   : push a new state. Calls newState->onEnter().
//   - pop()                            : remove the top state. Calls top->onExit().
//   - replace(std::unique_ptr<T> state): pop current + push new in one call.
//   - update(float dt)                 : forward to top state's update().
//   - render()                         : forward to top state's render().
//   - isEmpty() const                  : true if the stack is empty (game should exit).
//
// Implementation note: because this is a template, the implementation must live
// in this header file (or in a .inl file #included at the bottom of this header).
// You cannot put template method bodies in a .cpp file — the compiler needs to see
// them when it instantiates the template.
template <typename T>
class StateMachine
{
public:
    void push(std::unique_ptr<T> state)
    {
        enqueueOrApply(PendingOp{OpType::Push, std::move(state)});
    }

    void pop()
    {
        enqueueOrApply(PendingOp{OpType::Pop});
    }

    void replace(std::unique_ptr<T> state)
    {
        enqueueOrApply(PendingOp{OpType::Replace, std::move(state)});
    }

    void update(float dt)
    {
        if (m_states.empty() || m_deferringTransitions)
            return;

        TransitionGuard guard(*this);
        m_states.top()->update(dt);
        applyPending();
    }

    void handleInput()
    {
        if (m_states.empty() || m_deferringTransitions)
            return;

        TransitionGuard guard(*this);
        m_states.top()->handleInput();
        applyPending();
    }

    void render(float alpha) const
    {
        if (m_states.empty() || m_deferringTransitions)
            return;

        TransitionGuard guard(*const_cast<StateMachine *>(this));
        m_states.top()->render(alpha);
    }

    bool isEmpty() const { return m_states.empty(); }

    const char *currentStateDebugName() const
    {
        if (m_states.empty() || !m_states.top())
            return "<none>";
        return typeid(*m_states.top()).name();
    }

private:
    static constexpr std::size_t MaxTransitionsPerDrain = 1024;

    enum class OpType
    {
        Push,
        Pop,
        Replace
    };

    struct PendingOp
    {
        OpType type;
        std::unique_ptr<T> state;

        explicit PendingOp(OpType t, std::unique_ptr<T> s = nullptr)
            : type(t), state(std::move(s)) {}
    };

    class TransitionGuard
    {
    public:
        explicit TransitionGuard(StateMachine &machine)
            : m_machine(machine), m_uncaughtExceptions(std::uncaught_exceptions())
        {
            m_machine.m_deferringTransitions = true;
        }

        ~TransitionGuard()
        {
            if (std::uncaught_exceptions() > m_uncaughtExceptions)
                m_machine.m_pendingOps.clear();
            m_machine.m_deferringTransitions = false;
        }

    private:
        StateMachine &m_machine;
        int m_uncaughtExceptions;
    };

    void enqueueOrApply(PendingOp op)
    {
        if (m_deferringTransitions)
        {
            m_pendingOps.push_back(std::move(op));
            return;
        }

        TransitionGuard guard(*this);
        applyOp(std::move(op));
        applyPending();
    }

    void applyOp(PendingOp op)
    {
        switch (op.type)
        {
        case OpType::Push:
            applyPush(std::move(op.state));
            break;
        case OpType::Pop:
            applyPop();
            break;
        case OpType::Replace:
            applyReplace(std::move(op.state));
            break;
        }
    }

    void logTransition([[maybe_unused]] const char *op, [[maybe_unused]] const T *state, bool isReplace = false)
    {
        [[maybe_unused]] const char *suffix = isReplace ? " (replace)" : "";
        LOG_INFO("StateMachine", "%s -> %s%s", op, state ? typeid(*state).name() : "<null>", suffix);
        LOG_INFO("StateMachine", "TOP  -> %s", currentStateDebugName());
    }

    void applyPush(std::unique_ptr<T> state)
    {
        if (!state)
            return;
        state->onEnter();
        m_states.push(std::move(state));
        logTransition("PUSH", m_states.top().get());
    }

    void applyPop()
    {
        if (m_states.empty())
            return;
        [[maybe_unused]] const char *poppedName = typeid(*m_states.top()).name();
        m_states.top()->onExit();
        m_states.pop();
        LOG_INFO("StateMachine", "POP  -> %s", poppedName);
        LOG_INFO("StateMachine", "TOP  -> %s", currentStateDebugName());
    }

    // Does NOT touch m_pendingOps — performs the pop+push directly.
    void applyReplace(std::unique_ptr<T> state)
    {
        if (!state)
            return;

        if (!m_states.empty())
        {
            logTransition("POP ", m_states.top().get(), true);
            m_states.top()->onExit();
            m_states.pop();
        }

        state->onEnter();
        m_states.push(std::move(state));
        logTransition("PUSH", m_states.top().get(), true);
    }

    void applyPending()
    {
        std::size_t transitions = 0;
        while (!m_pendingOps.empty())
        {
            if (transitions == MaxTransitionsPerDrain)
                throw std::runtime_error("StateMachine exceeded the transition limit");

            PendingOp op = std::move(m_pendingOps.front());
            m_pendingOps.pop_front();
            applyOp(std::move(op));
            ++transitions;
        }
    }

    std::stack<std::unique_ptr<T>> m_states;
    mutable std::deque<PendingOp> m_pendingOps;
    mutable bool m_deferringTransitions = false;
};