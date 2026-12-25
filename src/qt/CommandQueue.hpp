#ifndef COMMANDQUEUE_HPP
#define COMMANDQUEUE_HPP


#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <type_traits>
#include <utility>

struct CommandParameter {
    virtual ~CommandParameter() = default;
};

template<typename CommandType> struct CommandMessage {
    CommandType command;
    std::unique_ptr<const CommandParameter> parameter;
};

template<typename CommandType> class CommandQueue {
public:
    using Message = CommandMessage<CommandType>;

    static_assert(std::is_enum_v<CommandType>);

    void push(CommandType command) {
        push({command, nullptr});
    }

    template<typename Parameter, typename... Args>
    void push(CommandType command, Args&&... args) {
        static_assert(std::is_base_of_v<CommandParameter, Parameter>);
        push({command, std::make_unique<const Parameter>(std::forward<Args>(args)...)});
    }

    void push(Message message) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            messages.push_back(std::move(message));
            pending.store(true, std::memory_order_release);
        }

        condition.notify_one();
    }

    std::optional<Message> try_pop() {
        if (!pending.load(std::memory_order_acquire)) {
            return std::nullopt;
        }

        std::lock_guard<std::mutex> lock(mutex);

        if (messages.empty()) {
            pending.store(false, std::memory_order_release);
            return std::nullopt;
        }

        Message message = std::move(messages.front());
        messages.pop_front();
        pending.store(!messages.empty(), std::memory_order_release);
        return message;
    }

    Message wait_pop() {
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait(lock, [this] { return !messages.empty(); });

        Message message = std::move(messages.front());
        messages.pop_front();
        pending.store(!messages.empty(), std::memory_order_release);
        return message;
    }

    void signal_activity() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            activity_signaled = true;
        }
        condition.notify_one();
    }

    void wait_for_activity(std::chrono::milliseconds timeout) {
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait_for(lock, timeout, [this] {
            return activity_signaled || !messages.empty();
        });
        activity_signaled = false;
    }

private:
    std::mutex mutex;
    std::condition_variable condition;
    std::deque<Message> messages;
    std::atomic_bool pending{false};
    // Keep signals that arrive between checking the audio buffers and waiting.
    bool activity_signaled = false;
};

#endif // COMMANDQUEUE_HPP
