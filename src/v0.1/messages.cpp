#include "messages.hpp"

namespace common_ns {

Message::Message(std::size_t capacity) : m_payload() {
  m_payload.reserve(capacity);
}

const byte_t *Message::data() const { return m_payload.data(); }
byte_t *Message::data() { return m_payload.data(); }

std::size_t Message::size() const { return m_payload.size(); }

le_return_t Message::clear() {
  m_payload.clear();
  return RETURN_CODE::SUCCESS;
}

le_return_t Message::assign(const byte_t *data, std::size_t size) {
  // m_payload.clear(); // ?
  m_payload.assign(data, data + size);
  return RETURN_CODE::SUCCESS;
}

le_return_t Message::appendData(const byte_t *data, std::size_t size) {
  m_payload.insert(m_payload.end(), data, data + size);
  return RETURN_CODE::SUCCESS;
}

le_return_t Message::appendDataFromMsg(const Message &msg) {
  m_payload.insert(m_payload.end(), msg.data(), msg.data() + msg.size());
  return RETURN_CODE::SUCCESS;
}

std::string Message::toString() const {
  return std::string(m_payload.begin(), m_payload.end());
}

std::string Message::toHexString() const {
  static constexpr char HEX_DIGITS[]{"0123456789abcdef"};
  std::string result;
  result.reserve(3 * m_payload.size());
  for (const auto &byte : m_payload) {
    result += HEX_DIGITS[byte >> 4];
    result += HEX_DIGITS[byte & 0x0F];
    result += ' ';
  }
  return result;
}

} // namespace common_ns
