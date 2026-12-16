#include <iostream>
#include <memory>
#include <string>

#include "common.hpp"
#include "events.hpp"
#include "handler.hpp"
#include "messages.hpp"
#include "protocols.hpp"

namespace common_ns {

// TO-DO : use helper Header classes for different types of messages

namespace {

std::string eventTypeToString(Event::EventType event_type) {
  switch (event_type) {
  case Event::EventType::SEND_MSG:
    return "SEND_MSG";
  case Event::EventType::RECV_MSG:
    return "RECV_MSG";
  default:
    return "DEFAULT";
  }
}

} // namespace

Handler::Handler(std::shared_ptr<queue_t> event_queue_ptr)
    : m_event_queue_ptr(event_queue_ptr) {};

le_return_t Handler::addAttachedEntities(entity_id_t nw_entity_id,
                                         entity_id_t dl_entity_id) {
  auto nw_entity = getEntity<nw_protocol_t>(nw_entity_id);
  auto dl_entity = getEntity<dl_protocol_t>(dl_entity_id);
  if (!nw_entity || !dl_entity) {
    return RETURN_CODE::FAILURE;
  }
  nw_entity->setDLEntity(dl_entity_id);
  dl_entity->setNwEntity(nw_entity_id);
  m_nw_entities[nw_entity_id] = NwEntityInfo{dl_entity_id};
  return RETURN_CODE::SUCCESS;
}

le_return_t Handler::addLink(entity_id_t dl_entity_id_a,
                             entity_id_t dl_entity_id_b) {
  if (!getEntity<dl_protocol_t>(dl_entity_id_a) ||
      !getEntity<dl_protocol_t>(dl_entity_id_b)) {
    return RETURN_CODE::FAILURE;
  }
  m_links[dl_entity_id_a].push_back(dl_entity_id_b);
  m_links[dl_entity_id_b].push_back(dl_entity_id_a);
  return RETURN_CODE::SUCCESS;
}

le_return_t Handler::removeEntity(entity_id_t entity_id) {
  if (m_entities.erase(entity_id) == 0) {
    return RETURN_CODE::FAILURE;
  }
  m_nw_entities.erase(entity_id);
  m_links.erase(entity_id);
  for (auto &[id, neighbors] : m_links) {
    std::erase(neighbors, entity_id);
  }
  return RETURN_CODE::SUCCESS;
}

le_return_t Handler::logMessage(std::shared_ptr<Message> msg_ptr) const {
  std::cout << "Received message :\n" << msg_ptr->toString() << std::endl;
  return RETURN_CODE::SUCCESS;
}

le_return_t Handler::addEvent(entity_id_t originating_entity_id,
                              const event_t &event) {
  if (m_entities.find(originating_entity_id) == m_entities.end() ||
      m_entities.find(event.getReceiverId()) == m_entities.end()) {
    return RETURN_CODE::FAILURE; // unknown originating or receiving entity
  }
  return m_event_queue_ptr->enqueue(event) ? RETURN_CODE::SUCCESS
                                           : RETURN_CODE::FAILURE;
}

le_return_t Handler::handleEvent(const event_t &event) {
  ++m_event_count;
  auto const &event_type = event.getEventType();
  auto const &receiver_id = event.getReceiverId();
  auto entity_info_iter = m_entities.find(receiver_id);
  if (entity_info_iter == m_entities.end()) {
    return RETURN_CODE::FAILURE; // receiver not found in m_entities
  }
  auto const &type_number = entity_info_iter->second.m_entity_type_number;
  auto msg_ptr = event.getMessage();

  if (isTypeMatchingTypeNumber<nw_protocol_t>(type_number)) {
    auto nw_entity = getEntity<nw_protocol_t>(receiver_id);
    std::cout << "[event " << m_event_count << "] "
              << eventTypeToString(event_type) << " -> Nw "
              << protocols::addressToString(nw_entity->getAddress())
              << std::endl;
    if (event_type == event_t::EventType::RECV_MSG) {
      // Message received by NwProtocol : either for it, or to be forwarded
      auto payload_ptr = nw_entity->receiveMessage(msg_ptr);
      if (payload_ptr) {
        m_delivered_messages[receiver_id].push_back(payload_ptr);
        logMessage(payload_ptr);
      }
      return RETURN_CODE::SUCCESS;
    }
    // Nw entities are the top layer for now, so nothing sends them SEND_MSG
    // Events : messages get sent by calling NwProtocol::sendMessage() directly
    return RETURN_CODE::FAILURE;
  } else if (isTypeMatchingTypeNumber<dl_protocol_t>(type_number)) {
    auto dl_entity = getEntity<dl_protocol_t>(receiver_id);
    std::cout << "[event " << m_event_count << "] "
              << eventTypeToString(event_type) << " -> DL #"
              << dl_entity->getAddress()
              << " (" << msg_ptr->size() << " bytes)" << std::endl;
    if (event_type == event_t::EventType::SEND_MSG) {
      // Nw entity wants to send a packet :
      // dest DL address | Nw packet
      using dl_address_t = dl_protocol_t::address_t;
      auto dest = msg_ptr->getDataAs<dl_address_t>(0);
      auto packet_ptr =
          std::make_shared<Message>(msg_ptr->size() - sizeof(dl_address_t));
      packet_ptr->appendData(msg_ptr->data() + sizeof(dl_address_t),
                             msg_ptr->size() - sizeof(dl_address_t));
      return dl_entity->sendMessage(packet_ptr, dest);
    } else if (event_type == event_t::EventType::RECV_MSG) {
      // Frame coming from the environment
      return dl_entity->receiveMessage(msg_ptr);
    }
  }
  return RETURN_CODE::FAILURE;
}

le_return_t Handler::transmitFrame(entity_id_t sender_dl_entity_id,
                                   std::shared_ptr<Message> frame_ptr) {
  auto links_iter = m_links.find(sender_dl_entity_id);
  if (links_iter == m_links.end()) {
    return RETURN_CODE::FAILURE; // sender isn't connected to anything
  }
  for (auto const &neighbor_id : links_iter->second) {
    // Each neighbor gets its own copy, as with a real medium
    auto frame_copy = std::make_shared<Message>(*frame_ptr);
    if (!m_event_queue_ptr->enqueue(
            Event(Event::EventType::RECV_MSG, neighbor_id, frame_copy))) {
      return RETURN_CODE::FAILURE;
    }
  }
  return RETURN_CODE::SUCCESS;
}

std::vector<std::shared_ptr<Message>> const &
Handler::getDeliveredMessages(entity_id_t nw_entity_id) {
  return m_delivered_messages[nw_entity_id];
}

} // namespace common_ns
