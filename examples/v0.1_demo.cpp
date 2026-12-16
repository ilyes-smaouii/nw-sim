/*
  v0.1 demo : "Typical program" from doc/specs.md

  Three nodes in a line, each with a NwProtocol entity (IP-like) attached to a
  DLProtocol entity (MAC-like) :

      A (10.1.0.10) ---- B (10.1.0.1) ---- C (10.2.0.10)
        DL #1              DL #2              DL #3

  A and C are not linked, so A's message to C has to be routed through B.
  The message is longer than a DL frame can carry, so it also gets split into
  several frames on each hop, and re-assembled on the other side.
*/

#include <iostream>
#include <memory>
#include <string>

#include "v0.1/engine.hpp"
#include "v0.1/handler.hpp"
#include "v0.1/messages.hpp"
#include "v0.1/protocols.hpp"

namespace cns = common_ns;
using nw_t = cns::Handler::nw_protocol_t;
using dl_t = cns::Handler::dl_protocol_t;

constexpr nw_t::address_t makeAddress(std::uint8_t a, std::uint8_t b,
                                      std::uint8_t c, std::uint8_t d) {
  return (nw_t::address_t{a} << 24) | (nw_t::address_t{b} << 16) |
         (nw_t::address_t{c} << 8) | nw_t::address_t{d};
}

int main() {
  // 1. Start Simulation Engine
  auto event_queue_ptr = std::make_shared<cns::Engine::queue_t>();
  cns::Engine engine{event_queue_ptr};

  // 2. Initialize Handler/Environment
  cns::Handler handler{event_queue_ptr};
  engine.setHandler(&handler);

  // 3. Add and initialize Protocol Entities
  constexpr auto A_ADDR = makeAddress(10, 1, 0, 10);
  constexpr auto B_ADDR = makeAddress(10, 1, 0, 1);
  constexpr auto C_ADDR = makeAddress(10, 2, 0, 10);
  constexpr dl_t::address_t A_DL{1}, B_DL{2}, C_DL{3};

  auto [res_a_dl, a_dl] = handler.emplaceEntity<dl_t>(A_DL);
  auto [res_b_dl, b_dl] = handler.emplaceEntity<dl_t>(B_DL);
  auto [res_c_dl, c_dl] = handler.emplaceEntity<dl_t>(C_DL);
  auto [res_a, a] = handler.emplaceEntity<nw_t>(A_ADDR, A_DL);
  auto [res_b, b] = handler.emplaceEntity<nw_t>(B_ADDR, B_DL);
  auto [res_c, c] = handler.emplaceEntity<nw_t>(C_ADDR, C_DL);

  handler.addAttachedEntities(a, a_dl);
  handler.addAttachedEntities(b, b_dl);
  handler.addAttachedEntities(c, c_dl);

  // Physical links : A - B and B - C
  handler.addLink(a_dl, b_dl);
  handler.addLink(b_dl, c_dl);

  // Static neighbor (ARP-like) and routing tables
  auto a_nw = handler.getEntity<nw_t>(a);
  auto b_nw = handler.getEntity<nw_t>(b);
  auto c_nw = handler.getEntity<nw_t>(c);
  a_nw->addNeighbor(B_ADDR, B_DL);
  a_nw->addRoute(C_ADDR, B_ADDR);
  b_nw->addNeighbor(A_ADDR, A_DL);
  b_nw->addNeighbor(C_ADDR, C_DL);
  c_nw->addNeighbor(B_ADDR, B_DL);
  c_nw->addRoute(A_ADDR, B_ADDR);

  // 4. Trigger Events : A sends a message to C
  std::string const text{
      "Hello, C ! This is A. This message is longer than what a single DL "
      "frame can carry, so it gets split into fragments on every hop, and "
      "re-assembled on the other side."};
  auto msg = std::make_shared<cns::Message>(text.size());
  msg->appendData(reinterpret_cast<cns::byte_t const *>(text.data()),
                  text.size());

  std::cout << "=== A (" << protocols::addressToString(A_ADDR)
            << ") sends " << text.size() << " bytes to C ("
            << protocols::addressToString(C_ADDR) << ") ===" << std::endl;
  if (a_nw->sendMessage(msg, C_ADDR) != cns::RETURN_CODE::SUCCESS) {
    std::cerr << "sendMessage() failed" << std::endl;
    return 1;
  }

  std::size_t executed_count{0};
  auto const run_res = engine.run(&executed_count);
  std::cout << "=== Engine done : " << executed_count << " events executed ==="
            << std::endl;

  // Check that C got exactly the message A sent
  auto const &delivered = handler.getDeliveredMessages(c);
  if (run_res != cns::RETURN_CODE::SUCCESS || delivered.size() != 1 ||
      delivered.front()->toString() != text) {
    std::cerr << "FAILED : C did not receive the expected message" << std::endl;
    return 1;
  }
  std::cout << "OK : C received A's message intact" << std::endl;
  return 0;
}
