#include <algorithm>
#include <iostream>
#include <memory>
#include <string>

// #include "common.hpp"
// #include "messages.hpp"
#include "common.hpp"
// #include "engine.hpp"  // [alt 1]
#include "handler.hpp" // [alt 2]
#include "messages.hpp"
#include "protocols.hpp"

namespace protocols {

namespace cns = common_ns;

std::string addressToString(std::uint32_t addr) {
  return std::to_string((addr >> 24) & 0xFF) + "." +
         std::to_string((addr >> 16) & 0xFF) + "." +
         std::to_string((addr >> 8) & 0xFF) + "." +
         std::to_string(addr & 0xFF);
}

// ---------------------------------------------------------------------------
// DLProtocol
// Member functions are defined here rather than in the header, since they need
// the full Handler definition ; the template is explicitly instantiated at the
// end of the file for the packet size(s) actually used.
// ---------------------------------------------------------------------------

template <std::size_t MAX_PACKET_SZ>
DLProtocol<MAX_PACKET_SZ>::DLProtocol(address_t const &address)
    : m_addr{address} {}

template <std::size_t MAX_PACKET_SZ>
typename DLProtocol<MAX_PACKET_SZ>::return_t
DLProtocol<MAX_PACKET_SZ>::setHandler(handler_t *handler,
                                      entity_id_t entity_id) {
  m_handler_ptr = handler;
  m_entity_id = entity_id;
  return cns::RETURN_CODE::SUCCESS;
}

template <std::size_t MAX_PACKET_SZ>
typename DLProtocol<MAX_PACKET_SZ>::return_t
DLProtocol<MAX_PACKET_SZ>::setNwEntity(entity_id_t entity_id) {
  m_nw_entity_id = entity_id;
  return cns::RETURN_CODE::SUCCESS;
}

template <std::size_t MAX_PACKET_SZ>
typename DLProtocol<MAX_PACKET_SZ>::address_t const &
DLProtocol<MAX_PACKET_SZ>::getAddress() const {
  return m_addr;
}

template <std::size_t MAX_PACKET_SZ>
bool DLProtocol<MAX_PACKET_SZ>::isValidAddress(address_t const &addr) {
  return addr != 0; // 0 is kept as "no address"
}

template <std::size_t MAX_PACKET_SZ>
typename DLProtocol<MAX_PACKET_SZ>::return_t
DLProtocol<MAX_PACKET_SZ>::sendMessage(std::shared_ptr<cns::Message> msg,
                                       address_t const &dest) {
  if (!isValidAddress(dest) || m_handler_ptr == nullptr) [[unlikely]] {
    return cns::RETURN_CODE::FAILURE;
  }
  std::size_t const msg_size = msg->size();
  // At least one frame, even for an empty message
  std::uint32_t const frag_count = static_cast<std::uint32_t>(
      std::max<std::size_t>(1, (msg_size + MAX_CHUNK_SIZE - 1) / MAX_CHUNK_SIZE));
  std::uint32_t const msg_id = m_next_msg_id++;
  for (std::uint32_t frag_index = 0; frag_index < frag_count; ++frag_index) {
    std::size_t const offset = frag_index * MAX_CHUNK_SIZE;
    std::size_t const chunk_size = std::min(MAX_CHUNK_SIZE, msg_size - offset);
    auto frame = std::make_shared<cns::Message>(sizeof(Header) + chunk_size);
    frame->appendData(Header{m_addr, dest, msg_id, frag_index, frag_count});
    frame->appendData(msg->data() + offset, chunk_size);
    std::cout << "  DL #" << m_addr << " : frame "
              << frag_index + 1 << "/" << frag_count << " ("
              << frame->size() << " bytes) -> DL #" << dest
              << std::endl;
    if (m_handler_ptr->transmitFrame(m_entity_id, frame) !=
        cns::RETURN_CODE::SUCCESS) {
      return cns::RETURN_CODE::FAILURE;
    }
  }
  return cns::RETURN_CODE::SUCCESS;
}

template <std::size_t MAX_PACKET_SZ>
typename DLProtocol<MAX_PACKET_SZ>::return_t
DLProtocol<MAX_PACKET_SZ>::receiveMessage(std::shared_ptr<cns::Message> msg) {
  if (msg->size() < sizeof(Header)) [[unlikely]] {
    return cns::RETURN_CODE::FAILURE; // malformed frame
  }
  auto const header = msg->getDataAs<Header>(0);
  if (header.receiver_addr != m_addr) {
    // Frame not intended for this entity (e.g. it reached all neighbors of
    // the sender), drop it
    std::cout << "  DL #" << m_addr
              << " : frame not for me, dropped" << std::endl;
    return cns::RETURN_CODE::SUCCESS;
  }
  if (header.frag_count == 0 || header.frag_index >= header.frag_count)
      [[unlikely]] {
    return cns::RETURN_CODE::FAILURE; // malformed frame
  }
  auto const key = std::make_pair(header.sender_addr, header.msg_id);
  auto &reassembly = m_reassemblies[key];
  reassembly.frag_count = header.frag_count;
  reassembly.fragments[header.frag_index] = std::vector<cns::byte_t>(
      msg->data() + sizeof(Header), msg->data() + msg->size());
  if (reassembly.fragments.size() < reassembly.frag_count) {
    return cns::RETURN_CODE::SUCCESS; // still waiting for other fragments
  }
  // All fragments received : re-assemble (std::map iterates in index order)
  auto packet = std::make_shared<cns::Message>();
  for (auto const &[index, chunk] : reassembly.fragments) {
    packet->appendData(chunk.data(), chunk.size());
  }
  m_reassemblies.erase(key);
  std::cout << "  DL #" << m_addr << " : re-assembled "
            << packet->size() << " bytes from " << header.frag_count
            << " frame(s), passing them up" << std::endl;
  cns::Event event{cns::Event::EventType::RECV_MSG, m_nw_entity_id, packet};
  return m_handler_ptr->addEvent(m_entity_id, event);
}

// Explicit instantiation for the packet size used by NwProtocol and Handler
template class DLProtocol<DEFAULT_DL_MAX_PACKET_SIZE>;

// ---------------------------------------------------------------------------
// NwProtocol
// ---------------------------------------------------------------------------

NwProtocol::NwProtocol(/* std::shared_ptr<engine_t> engine_ptr, */
                       address_t const &address,
                       dl_address_t const &attached_dl_address)
    : /* m_engine_ptr(engine_ptr), */ m_addr{address},
      m_attached_dl_address(attached_dl_address) {}

NwProtocol::return_t NwProtocol::setHandler(handler_t *handler,
                                            entity_id_t entity_id) {
  m_handler_ptr = handler;
  m_entity_id = entity_id;
  return cns::RETURN_CODE::SUCCESS;
}

NwProtocol::return_t NwProtocol::setDLEntity(entity_id_t entity_id) {
  m_dl_entity_id = entity_id;
  return cns::RETURN_CODE::SUCCESS;
}

NwProtocol::address_t const &NwProtocol::getAddress() const { return m_addr; }

NwProtocol::return_t NwProtocol::addNeighbor(address_t const &nw_address,
                                             dl_address_t const &dl_address) {
  if (!isValidAddress(nw_address) || !dl_protocol_t::isValidAddress(dl_address))
      [[unlikely]] {
    return cns::RETURN_CODE::FAILURE;
  }
  m_neighbors[nw_address] = dl_address;
  return cns::RETURN_CODE::SUCCESS;
}

NwProtocol::return_t NwProtocol::addRoute(address_t const &dest,
                                          address_t const &next_hop) {
  if (!isValidAddress(dest) || !m_neighbors.contains(next_hop)) [[unlikely]] {
    return cns::RETURN_CODE::FAILURE; // next hop must be a known neighbor
  }
  m_routing_table[dest] = next_hop;
  return cns::RETURN_CODE::SUCCESS;
}

bool NwProtocol::isValidAddress(address_t const &addr) {
  return (addr & 0xFFFF0000) > 0;
}

NwProtocol::address_t NwProtocol::getGateway(address_t const &dest) const {
  return (dest & 0xFFFF0000) | 0x00000001;
}

NwProtocol::address_t NwProtocol::getNextHop(address_t const &dest) const {
  if (m_neighbors.contains(dest)) {
    return dest;
  }
  if (auto iter = m_routing_table.find(dest); iter != m_routing_table.end()) {
    return iter->second;
  }
  return getGateway(dest);
}

NwProtocol::dl_address_t
NwProtocol::getDLAddress(address_t const &nw_address) const {
  auto iter = m_neighbors.find(nw_address);
  return iter == m_neighbors.end() ? dl_address_t{0} : iter->second;
}

NwProtocol::return_t
NwProtocol::sendMessage(std::shared_ptr<cns::Message> msg_ptr,
                        address_t const &dest) {
  // sender addr | receiver addr | payload data
  std::size_t res_size = sizeof(Header) + msg_ptr->size();
  auto packet_ptr = std::make_shared<cns::Message>(res_size);
  packet_ptr->appendData(Header{m_addr, dest});
  packet_ptr->appendDataFromMsg(*msg_ptr); // append original payload data
  std::cout << "  Nw " << addressToString(m_addr) << " : sending "
            << msg_ptr->size() << " bytes to " << addressToString(dest)
            << std::endl;
  return forwardPacket(packet_ptr, dest);
}

NwProtocol::return_t
NwProtocol::forwardPacket(std::shared_ptr<cns::Message> packet_ptr,
                          address_t const &dest) {
  if (m_handler_ptr == nullptr) [[unlikely]] {
    return cns::RETURN_CODE::FAILURE;
  }
  address_t const next_hop_addr = getNextHop(dest);
  dl_address_t const next_hop_dl_addr = getDLAddress(next_hop_addr);
  if (!dl_protocol_t::isValidAddress(next_hop_dl_addr)) {
    std::cout << "  Nw " << addressToString(m_addr) << " : no route to "
              << addressToString(dest) << ", dropped" << std::endl;
    return cns::RETURN_CODE::FAILURE;
  }
  std::cout << "  Nw " << addressToString(m_addr) << " : next hop for "
            << addressToString(dest) << " is " << addressToString(next_hop_addr)
            << " (DL #" << next_hop_dl_addr << ")"
            << std::endl;
  // [alt 2] [Handler]
  // Event for the attached DL entity : next hop DL address | Nw packet
  auto res_msg = std::make_shared<cns::Message>(sizeof(next_hop_dl_addr) +
                                                packet_ptr->size());
  res_msg->appendData(next_hop_dl_addr);
  res_msg->appendDataFromMsg(*packet_ptr);
  event_t event{event_t::EventType::SEND_MSG, m_dl_entity_id, res_msg};
  return m_handler_ptr->addEvent(
      m_entity_id,
      event); // add Event that will transmit message to the attached DL Entity
}

std::shared_ptr<cns::Message>
NwProtocol::receiveMessage(std::shared_ptr<cns::Message> msg_ptr) {
  // sender addr | receiver addr | payload data
  if (msg_ptr->size() < sizeof(Header)) [[unlikely]] {
    return {}; // malformed packet, drop it
  }
  auto const header = msg_ptr->getDataAs<Header>(0);
  if (header.receiver_addr != m_addr) {
    // Message not intended for this entity : route it towards its destination
    // TO-DO : add a TTL, so a bad routing table can't make packets loop forever
    std::cout << "  Nw " << addressToString(m_addr) << " : packet for "
              << addressToString(header.receiver_addr) << ", forwarding"
              << std::endl;
    forwardPacket(msg_ptr, header.receiver_addr);
    return {};
  }
  auto payload = std::make_shared<cns::Message>(msg_ptr->size() - sizeof(Header));
  payload->appendData(msg_ptr->data() + sizeof(Header),
                      msg_ptr->size() - sizeof(Header));
  std::cout << "  Nw " << addressToString(m_addr) << " : packet from "
            << addressToString(header.sender_addr) << " delivered ("
            << payload->size() << " bytes)" << std::endl;
  return payload;
}

} // namespace protocols
