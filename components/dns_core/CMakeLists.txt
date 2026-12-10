idf_component_register(SRCS "dns_core.c" "dns_engine.c" "dns_compact.c" "dns_route.c" "dns_transport.c" "dns_perf.c"
  INCLUDE_DIRS "include" REQUIRES lwip)
