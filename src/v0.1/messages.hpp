#pragma once

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "common.hpp"

namespace common_ns {

// TO-DO : desc + implementation
class Message {
public:
  using payload_t = std::vector<byte_t>;

  /*
   * Constructs a new Message with the specified capacity.
   */
  Message(std::size_t capacity = 0);

  const byte_t *data() const;
  byte_t *data();

  /*
    Returns payload size
  */
  std::size_t size() const;

  /*
    Returns string of hex values contained in payload interpreted as binary
    stream, dividing it into blocks of four bits each
   */
  std::string toHexString() const;
  /*
    Returns string contained in payload, assuming the binary data of the payload
    can be interpreted as a string
   */
  std::string toString() const;

  /*
    Clears all payload data
   */
  le_return_t clear();

  /*
    Overwrites payload data
   */
  le_return_t assign(const byte_t *data, std::size_t size);

  /*
    Returns a copy of the sizeof(T) bytes found at offset, interpreted as a T.
    Uses std::memcpy rather than reinterpret_cast, since the latter would
    cast away const and break alignment/strict aliasing rules (UB).
   */
  template <typename T> T getDataAs(std::size_t offset) const {
    static_assert(std::is_trivially_copyable_v<T>);
    auto _size = size();
    if (offset + sizeof(T) > _size) [[unlikely]] {
      throw std::runtime_error("Message::getDataAs() error : offset (" +
                               std::to_string(offset) + ") + sizeof(T) (" +
                               std::to_string(sizeof(T)) + ") > size (" +
                               std::to_string(_size) + ") !");
    }
    T res;
    std::memcpy(&res, m_payload.data() + offset, sizeof(T));
    return res;
  }

  // Note on overloading : without the `requires` clauses below, a call like
  // appendData(msg.data(), size) on a non-const msg would pick the template
  // (T = byte_t *, exact match) over the non-template overload (which needs a
  // byte_t * --> const byte_t * conversion), and append the pointer itself.

  /*
    Appends data to the end of the payload
  */
  le_return_t appendData(const byte_t *data, std::size_t size);
  le_return_t appendDataFromMsg(const Message &msg);

  /*
    Appends data to the end of the payload
  */
  template <typename T>
    requires(!std::is_pointer_v<T>)
  le_return_t appendData(const T &data, std::size_t size) {
    if (size > sizeof(T)) [[unlikely]] {
      return RETURN_CODE::FAILURE; // Size exceeds the size of the data type
    }
    const byte_t *byte_data = reinterpret_cast<const byte_t *>(&data);
    m_payload.insert(m_payload.end(), byte_data, byte_data + size);
    return RETURN_CODE::SUCCESS;
  }

  /*
    Appends data to the end of the payload
  */
  template <typename T>
    requires(!std::is_pointer_v<T>)
  le_return_t appendData(const T &data) {
    return appendData(data, sizeof(T));
  }

protected:
  payload_t m_payload;
};

} // namespace common_ns