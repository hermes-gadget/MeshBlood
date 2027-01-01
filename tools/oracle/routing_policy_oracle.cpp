
#include <cstdio>
#include "helpers/RoutingPolicy.h"
using namespace mesh;
static Packet mk(uint8_t rt, uint8_t pt, uint8_t hops, uint16_t code=1) {
  Packet p; p.header = rt | (pt << PH_TYPE_SHIFT);
  p.setPathHashSizeAndCount(1, hops); p.payload_len = 1;
  if (rt == ROUTE_TYPE_TRANSPORT_FLOOD) p.transport_codes[0] = code;
  return p;
}
int main() {
  auto f0 = mk(ROUTE_TYPE_FLOOD, PAYLOAD_TYPE_RESPONSE, 0);
  printf("unscoped0=%d\n", (int)isFloodHopLimitExceeded(&f0,64,0,8));
  for (int h=0;h<4;h++){ auto s=mk(ROUTE_TYPE_TRANSPORT_FLOOD,PAYLOAD_TYPE_RESPONSE,(uint8_t)h); printf("scoped_h%d=%d ", h, (int)isFloodHopLimitExceeded(&s,64,0,8)); } printf("\n");
  auto ok2 = mk(ROUTE_TYPE_FLOOD, PAYLOAD_TYPE_RESPONSE, 2);
  auto too3 = mk(ROUTE_TYPE_FLOOD, PAYLOAD_TYPE_RESPONSE, 3);
  printf("up2=%d up3=%d\n", (int)isFloodHopLimitExceeded(&ok2,64,3,8), (int)isFloodHopLimitExceeded(&too3,64,3,8));
  printf("route=%d,%d,%d,%d,%d scope=%d,%d,%d,%d\n",
    (int)chooseReplyRoute(true,false,false),(int)chooseReplyRoute(true,false,true),(int)chooseReplyRoute(false,true,true),(int)chooseReplyRoute(false,false,true),(int)chooseReplyRoute(false,false,false),
    (int)chooseReplyScope(true,false,false),(int)chooseReplyScope(false,true,true),(int)chooseReplyScope(false,false,true),(int)chooseReplyScope(false,false,false));
  return 0;
}
