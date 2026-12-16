#pragma once

#include "common.hpp"
#include "messages.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>

namespace common_ns {

// TO-DO : desc + implementation
// TO-DO : figure out universal spec for Events : should be suitable for
// entities transmitting both downwards and upwards, and all other uses

class Event {

public:
  using msg_t = Message;

  enum class EventType : std::uint32_t {
    DEFAULT = 0,
    SEND_MSG =
        1, // Layer N+1 wants to send/encode message, sends it through Layer N
    RECV_MSG = 2, // Layer N has received/decoded message, and transmits it to
                  // Layer N+1
  };

  struct Header {
    // entity_id_t m_originating_entity_id{}; // entity that created the Event
    EventType m_event_type{};
    entity_id_t m_receiver_id{}; // entity that should process the Event
  };

  // Needed so EventQueue can store Events in an std::array
  Event() = default;
  Event(/* entity_id_t const &originating_entity_id,  */ EventType event_type,
        entity_id_t receiver_id, std::shared_ptr<Message> msg);

  std::shared_ptr<msg_t> getMessage() const;
  EventType const &getEventType() const;
  entity_id_t const &getReceiverId() const;

protected:
  Header m_header{};
  std::shared_ptr<msg_t> m_msg{};
};

/*
  FIFO ring buffer : Events are processed in the same order they were added in.
  One slot is always kept empty to tell "full" apart from "empty", so the queue
  holds at most MAX_QUEUE_SIZE - 1 Events.
 */
template <std::size_t MAX_QUEUE_SIZE> class EventQueue {
public:
  using event_t = Event;

  EventQueue() = default;

  bool isEmpty() const { return m_head == m_tail; }
  bool isFull() const { return (m_tail + 1) % MAX_QUEUE_SIZE == m_head; }
  std::size_t getSize() const {
    return (m_tail - m_head + MAX_QUEUE_SIZE) % MAX_QUEUE_SIZE;
  }

  /*
    Adds event at the end of the queue. Returns false if the queue is full.
   */
  bool enqueue(const event_t &event) {
    if (isFull()) [[unlikely]] {
      return false;
    }
    m_queue[m_tail] = event;
    m_tail = (m_tail + 1) % MAX_QUEUE_SIZE;
    return true;
  }
  /*
    Removes and returns the Event at the front of the queue.
    Returned by value : a reference to the slot could be overwritten by a later
    enqueue(). Throws if the queue is empty.
   */
  event_t pop() {
    if (isEmpty()) [[unlikely]] {
      throw std::out_of_range("EventQueue::pop() error : queue is empty !");
    }
    event_t res = std::move(m_queue[m_head]);
    m_queue[m_head] = event_t{};
    m_head = (m_head + 1) % MAX_QUEUE_SIZE;
    return res;
  }

protected:
  std::size_t m_head{0};
  std::size_t m_tail{0};
  std::array<event_t, MAX_QUEUE_SIZE> m_queue{};
};

} // namespace common_ns