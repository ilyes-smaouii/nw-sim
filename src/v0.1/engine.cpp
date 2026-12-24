#include <iostream>

#include "common.hpp"
#include "engine.hpp"
#include "handler.hpp"

namespace common_ns {

Engine::Engine(std::shared_ptr<queue_t> event_queue_ptr)
    : m_event_queue_ptr(event_queue_ptr) {}

le_return_t Engine::setHandler(Handler *handler) {
  m_handler = handler;
  return RETURN_CODE::SUCCESS;
}

le_return_t Engine::run(std::size_t *executed_count) {
  if (m_handler == nullptr) [[unlikely]] {
    return RETURN_CODE::FAILURE;
  }
  le_return_t res = RETURN_CODE::SUCCESS;
  std::size_t count{0};
  while (!m_event_queue_ptr->isEmpty()) {
    Event event = m_event_queue_ptr->pop();
    ++count;
    if (m_handler->handleEvent(event) != RETURN_CODE::SUCCESS) {
      std::cout << "[engine] event #" << count << " failed" << std::endl;
      res = RETURN_CODE::FAILURE;
    }
  }
  if (executed_count != nullptr) {
    *executed_count = count;
  }
  return res;
}

le_return_t Engine::addEvent(const Event &event) {
  return m_event_queue_ptr->enqueue(event) ? RETURN_CODE::SUCCESS
                                           : RETURN_CODE::FAILURE;
}

le_return_t Engine::clearQueue() {
  while (!m_event_queue_ptr->isEmpty()) {
    m_event_queue_ptr->pop();
  }
  return RETURN_CODE::SUCCESS;
}

} // namespace common_ns
