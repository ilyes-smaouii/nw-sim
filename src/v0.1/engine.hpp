#pragma once

#include <array>
#include <memory>

#include "common.hpp"
// #include "messages.hpp"
#include "events.hpp"

namespace common_ns {

class Handler;

/*
  Simulation Engine : pops Events from the Event Queue, in the order they were
  added in, and hands each of them to the Handler, which dispatches it to its
  receiver.
 */
class Engine {
public:
  using queue_t = EventQueue<MAX_EVENT_QUEUE_SIZE>;

  Engine(std::shared_ptr<queue_t> event_queue_ptr);

  /*
    Sets the Handler that Events get dispatched to. The Handler must outlive
    the Engine (raw pointer, not owned).
   */
  le_return_t setHandler(Handler *handler);

  /*
    Executes Events until the Event Queue is empty (rather than looping
    forever, so a simulation can end), and returns the number of Events
    executed through executed_count if it isn't null.
    Returns FAILURE if no Handler was set, or if an Event failed.
   */
  le_return_t run(std::size_t *executed_count = nullptr);
  le_return_t addEvent(const Event &event);
  le_return_t clearQueue();

protected:
  std::shared_ptr<queue_t> m_event_queue_ptr;
  Handler *m_handler{};
};

} // namespace common_ns