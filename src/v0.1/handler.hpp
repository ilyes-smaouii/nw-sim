#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "common.hpp"
#include "events.hpp"
#include "messages.hpp"
#include "protocols.hpp"

// #include "engine.hpp"

namespace common_ns {

constexpr std::size_t MAX_DL_PACKET_SIZE{protocols::DEFAULT_DL_MAX_PACKET_SIZE};

// Forward declaration ?
// TO-DO : check whether this should be here/what that's about
class Engine;

/*
  Handler : owns the Protocol Entities, and plays the part of the (physical)
  environment they live in.
  - Dispatches the Events popped by the Engine to their receiving entity.
  - Carries DL frames between DL entities that share a link (cable, WiFi...).
 */
class Handler {
public:
  using queue_t = EventQueue<MAX_EVENT_QUEUE_SIZE>;
  using nw_protocol_t = protocols::NwProtocol;
  // was DLProtocol<MAX_EVENT_QUEUE_SIZE>, which didn't match the DL type used
  // by NwProtocol
  using dl_protocol_t = protocols::DLProtocol<MAX_DL_PACKET_SIZE>;

#define APPLY_ON_ALL_HANDLED_ENTITY_TYPES(X)                                   \
  X(1, nw_protocol_t) X(2, dl_protocol_t)
#define DEF_PROTOCOL_TYPE(entity_type_number, protocol_t)                      \
  using protocol_t_##entity_type_number = protocol_t;
  APPLY_ON_ALL_HANDLED_ENTITY_TYPES(DEF_PROTOCOL_TYPE)
#undef DEF_PROTOCOL_TYPE
  using event_t = Event;

  /*
    Returns the type number associated with protocol type T (0 if T is not
    handled).
    Note : explicit specializations are not allowed at class scope in standard
    C++ (GCC rejects them), so this uses a chain of `if constexpr` instead.
   */
  template <typename T> static constexpr std::uint32_t getTypeNumber() {
#define DEFINE_ENTITY_TYPE(entity_type_number, protocol_t)                     \
  if constexpr (std::is_same_v<T, protocol_t>) {                               \
    return entity_type_number;                                                 \
  } else
    APPLY_ON_ALL_HANDLED_ENTITY_TYPES(DEFINE_ENTITY_TYPE) {
      return 0;
    }
#undef DEFINE_ENTITY_TYPE
  }

  template <typename T>
  constexpr bool isTypeMatchingTypeNumber(std::uint32_t type_number) {
    return (type_number == getTypeNumber<T>());
  };

  struct EntityInfo {
    // Handler owns its entities. The actual type is given by
    // m_entity_type_number (see getTypeNumber()).
    std::shared_ptr<void> m_entity_ptr;
    std::uint32_t m_entity_type_number;
  };

  struct NwEntityInfo {
    entity_id_t m_dl_entity_id{};
  };

  Handler(std::shared_ptr<queue_t> event_queue_ptr);

  /*
    Attaches a NwProtocol entity to the DLProtocol entity it sends its
    messages through (and receives them from)
   */
  le_return_t addAttachedEntities(entity_id_t nw_entity_id,
                                  entity_id_t dl_entity_id);
  /*
    Connects two DL entities through the environment (think of a cable) :
    frames sent by one of them reach the other one, and vice versa.
   */
  le_return_t addLink(entity_id_t dl_entity_id_a, entity_id_t dl_entity_id_b);
  /*
    Constructs a new entity of type T (T must be one of the handled protocol
    types) from args, and adds it to the Handler.
    Returns (SUCCESS, id of the new entity), or (FAILURE, 0) if T isn't handled
   */
  template <typename T, typename... Args>
  std::pair<le_return_t, entity_id_t> emplaceEntity(Args &&...args) {
    constexpr std::uint32_t type_number = getTypeNumber<T>();
    if constexpr (type_number == 0) {
      return {RETURN_CODE::FAILURE, 0};
    } else {
      auto entity_ptr = std::make_shared<T>(std::forward<Args>(args)...);
      entity_id_t const entity_id = m_next_entity_id++;
      entity_ptr->setHandler(this, entity_id);
      m_entities[entity_id] = EntityInfo{entity_ptr, type_number};
      return {RETURN_CODE::SUCCESS, entity_id};
    }
  }
  /*
    Returns the entity with the given id, or nullptr if it doesn't exist or
    isn't of type T
   */
  template <typename T> std::shared_ptr<T> getEntity(entity_id_t entity_id) {
    auto iter = m_entities.find(entity_id);
    if (iter == m_entities.end() ||
        !isTypeMatchingTypeNumber<T>(iter->second.m_entity_type_number)) {
      return nullptr;
    }
    return std::static_pointer_cast<T>(iter->second.m_entity_ptr);
  }
  le_return_t removeEntity(entity_id_t entity_id);
  le_return_t logMessage(std::shared_ptr<Message> msg_ptr) const;
  /*
  Handle Event from Engine/Scheduler : calls the receiving entity
   */
  le_return_t handleEvent(const event_t &event);

  /*
    Add a new event
   */
  le_return_t addEvent(entity_id_t originating_entity_id,
                       const event_t &event);

  /*
    Called by a DL entity to put a frame "on the wire" : every DL entity linked
    to the sender gets a RECV_MSG Event carrying a copy of the frame. Filtering
    on the receiver address is up to the DL entities.
   */
  le_return_t transmitFrame(entity_id_t sender_dl_entity_id,
                            std::shared_ptr<Message> frame_ptr);

  /*
    Messages delivered to the given Nw entity so far (for checks/tests)
   */
  std::vector<std::shared_ptr<Message>> const &
  getDeliveredMessages(entity_id_t nw_entity_id);

protected:
  std::unordered_map<entity_id_t, EntityInfo> m_entities{};
  std::unordered_map<entity_id_t, NwEntityInfo> m_nw_entities{};
  // DL entity id --> ids of the DL entities it's linked to
  std::unordered_map<entity_id_t, std::vector<entity_id_t>> m_links{};
  std::unordered_map<entity_id_t, std::vector<std::shared_ptr<Message>>>
      m_delivered_messages{};
  std::shared_ptr<queue_t> m_event_queue_ptr{};
  entity_id_t m_next_entity_id{1}; // 0 is kept as "no entity"
  std::size_t m_event_count{0};    // for traces

#undef APPLY_ON_ALL_HANDLED_ENTITY_TYPES
};

} // namespace common_ns