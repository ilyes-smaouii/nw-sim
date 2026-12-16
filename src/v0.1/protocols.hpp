#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "common.hpp"
// #include "handler.hpp"
// #include "engine.hpp" // [alt 1]
#include "events.hpp"
#include "messages.hpp"

/*
  The idea, here, is to define two protocols, NwProtocol and DLProtocol
  that are very simple versions of a network and datalink protocols.
  NwProtocol takes care of routing data through a network of NwProtocol
  entities, and DLProtcol has to dis-assemble and re-assemble messages which it
  can send to other DLProtocol entities, as it has the constraint of a maximum
  packet size
  */

namespace common_ns {
class Handler;
}

namespace protocols {

namespace cns = common_ns;

constexpr std::size_t DEFAULT_DL_MAX_PACKET_SIZE{128};

/*
  DLProtocol is some sort of datalink protocol : there's a limit on to how
  much data a single DLProtocol packet can carry.
  Roughly plays the part of MAC : it sends frames to neighbors through the
  environment (the Handler), and only accepts frames addressed to itself.

  Frame format (all fields are address_t-sized, host byte order) :
  sender DL addr | receiver DL addr | msg id | fragment index | fragment count
  | payload chunk
 */
template <std::size_t MAX_PACKET_SZ> class DLProtocol {
public:
  using address_t = std::uint32_t;
  using return_t = cns::le_return_t;
  using entity_id_t = cns::entity_id_t;
  using handler_t = cns::Handler;
  using message_t = cns::Message;

  static constexpr std::size_t MAX_PACKET_SIZE{MAX_PACKET_SZ};

  struct Header {
    address_t sender_addr;
    address_t receiver_addr;
    std::uint32_t msg_id;     // same for all fragments of a given message
    std::uint32_t frag_index; // index of this fragment, starting at 0
    std::uint32_t frag_count; // total number of fragments for this message
  };

  static constexpr std::size_t MAX_CHUNK_SIZE{MAX_PACKET_SIZE - sizeof(Header)};
  static_assert(MAX_PACKET_SIZE > sizeof(Header),
                "DLProtocol : MAX_PACKET_SIZE too small to fit a header");

  DLProtocol(address_t const &address);

  /*
    Called by the Handler when the entity is added to it
   */
  return_t setHandler(handler_t *handler, entity_id_t entity_id);
  /*
    Sets the id of the (higher layer) NwProtocol entity that re-assembled
    messages get passed on to
   */
  return_t setNwEntity(entity_id_t entity_id);

  address_t const &getAddress() const;

  /*
    Checks whether addr is a valid DLProtocol address
   */
  static bool isValidAddress(address_t const &addr);

  /*
    Send message msg to destination dest, identified by its DLProtocol address
    The message gets split into as many frames as needed, which are handed to
    the Handler (the environment) for transmission.
   */
  return_t sendMessage(std::shared_ptr<cns::Message> msg,
                       address_t const &dest);

  /*
    Process received message
    Message payload data should contain sender and receiver address, so no need
    to specify an address in the function call
    Message received here is actually only a fragment, which the DLProtocol
    entity can use to re-assemble a message detined for the higher layer
    NwProtocol entity
    Frames addressed to another entity are dropped.
  */
  return_t receiveMessage(std::shared_ptr<cns::Message> msg);

protected:
  // Fragments received so far for a message, indexed by fragment index
  struct Reassembly {
    std::uint32_t frag_count{};
    std::map<std::uint32_t, std::vector<cns::byte_t>> fragments{};
  };

  entity_id_t m_entity_id{};
  address_t m_addr{};
  entity_id_t m_nw_entity_id{};
  std::uint32_t m_next_msg_id{0};
  // key : (sender address, msg id)
  std::map<std::pair<address_t, std::uint32_t>, Reassembly> m_reassemblies{};
  // Handler outlives the entities it owns, so a raw pointer is enough (and
  // avoids a shared_ptr cycle, since the Handler owns the entities)
  handler_t *m_handler_ptr{};
};

/*
  NwProtocol is some sort of IP-like protocol : each entity has an address,
  and messages get routed through other NwProtocol entities to reach their
  destination. Other than that, no particular constraints.

  Packet format : sender Nw addr | receiver Nw addr | payload
 */
class NwProtocol {
public:
  using address_t = std::uint32_t;
  using return_t = cns::le_return_t;
  using entity_id_t = cns::entity_id_t;
  using dl_protocol_t = DLProtocol<DEFAULT_DL_MAX_PACKET_SIZE>;
  using dl_address_t = dl_protocol_t::address_t;
  // TO-DO : make a choice here
  // using engine_t = cns::Engine;   // [alt 1]
  using handler_t = cns::Handler; // [alt 2]
  using event_t = cns::Event;
  using message_t = cns::Message;

  // TO-DO : clarify header content
  struct Header {
    /*
      Sender address first so an NwProtocol entity can, in relevant cases,
      transfert/route a message without needlessly reading the rest of the
      header/message
    */
    address_t sender_addr;
    address_t receiver_addr;
  };

  NwProtocol(/* std::shared_ptr<engine_t> engine_ptr, [alt 1] */ address_t const
                 &address,
             dl_address_t const &attached_dl_address);

  /*
    Called by the Handler when the entity is added to it
   */
  return_t setHandler(handler_t *handler, entity_id_t entity_id);
  return_t setDLEntity(entity_id_t entity_id);

  address_t const &getAddress() const;

  /*
    Declares a directly reachable neighbor (one DL hop away), along with its
    DL address. Plays the part of a static ARP table.
   */
  return_t addNeighbor(address_t const &nw_address,
                       dl_address_t const &dl_address);
  /*
    Adds an entry to the static routing table : messages for dest get sent to
    next_hop, which must be a neighbor.
   */
  return_t addRoute(address_t const &dest, address_t const &next_hop);

  /*
    Checks whether addr is a valid NwProtocol address
   */
  static bool isValidAddress(address_t const &addr);

  /*
    Returns the gateway address for the given destination address. For v0.1,
    I'll just assume all networds are of type A.B.C.D/16, and that the gateway
    is always A.B.0.1
    Only used as a fallback, when dest is neither a neighbor nor in the
    routing table.
  */
  address_t getGateway(address_t const &dest) const;

  /*
    Returns the next hop for a given destination : dest itself if it is a
    neighbor, else the routing table entry, else getGateway(dest)
   */
  address_t getNextHop(address_t const &dest) const;

  /*
    Returns corresponding DL address for a given Nw address (0 if the address
    isn't a known neighbor)
   */
  dl_address_t getDLAddress(address_t const &nw_address) const;

  /*
    Send message msg to destination dest, identified by its NwProtocol address
   */
  return_t sendMessage(std::shared_ptr<cns::Message> msg_ptr,
                       address_t const &dest);

  /*
    Process received message
    Message payload data should contain sender and receiver address, so no need
    to specify an address in the function call
    Returns the payload if the message was intended for this entity, and
    nullptr otherwise (message forwarded to the next hop, or dropped).
   */
  std::shared_ptr<cns::Message>
  receiveMessage(std::shared_ptr<cns::Message> msg_ptr);

protected:
  /*
    Sends an already built packet (header included) to the next hop for dest,
    through the attached DL entity
   */
  return_t forwardPacket(std::shared_ptr<cns::Message> packet_ptr,
                         address_t const &dest);

  entity_id_t m_entity_id{};
  address_t m_addr{};
  dl_address_t m_attached_dl_address{};
  entity_id_t m_dl_entity_id{};
  std::unordered_map<address_t, dl_address_t> m_neighbors{};
  std::unordered_map<address_t, address_t> m_routing_table{};
  // std::shared_ptr<engine_t> m_engine_ptr{}; // [alt 1]
  // Handler outlives the entities it owns, so a raw pointer is enough (and
  // avoids a shared_ptr cycle, since the Handler owns the entities)
  handler_t *m_handler_ptr{};
};

/*
  Formats a 32-bit address as A.B.C.D (for traces)
 */
std::string addressToString(std::uint32_t addr);

} // namespace protocols
