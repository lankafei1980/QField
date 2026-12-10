cmake_minimum_required(VERSION 3.22.1)
project(rtkengine C)

set(RTKLIB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(rtkengine SHARED
    rtklib_jni.c
    ${RTKLIB_DIR}/rtkcmn.c
    ${RTKLIB_DIR}/rtkpos.c
    ${RTKLIB_DIR}/pntpos.c
    ${RTKLIB_DIR}/ppp.c
    ${RTKLIB_DIR}/ppp_ar.c
    ${RTKLIB_DIR}/rtcm.c
    ${RTKLIB_DIR}/rtcm2.c
    ${RTKLIB_DIR}/rtcm3.c
    ${RTKLIB_DIR}/rtcm3e.c
    ${RTKLIB_DIR}/ephemeris.c
    ${RTKLIB_DIR}/lambda.c
    ${RTKLIB_DIR}/solution.c
    ${RTKLIB_DIR}/stream.c
    ${RTKLIB_DIR}/rtksvr.c
    ${RTKLIB_DIR}/options.c
    ${RTKLIB_DIR}/datum.c
    ${RTKLIB_DIR}/geoid.c
    ${RTKLIB_DIR}/tides.c
    ${RTKLIB_DIR}/sbas.c
    ${RTKLIB_DIR}/ionex.c
    ${RTKLIB_DIR}/preceph.c
    ${RTKLIB_DIR}/trace.c
    ${RTKLIB_DIR}/sofa.c
    ${RTKLIB_DIR}/rinex.c
    ${RTKLIB_DIR}/rcvraw.c
    ${RTKLIB_DIR}/convgpx.c
    ${RTKLIB_DIR}/convkml.c
    ${RTKLIB_DIR}/convrnx.c
    ${RTKLIB_DIR}/postpos.c
    ${RTKLIB_DIR}/download.c
    ${RTKLIB_DIR}/gis.c
    ${RTKLIB_DIR}/tle.c
    ${RTKLIB_DIR}/rcv/novatel.c
    ${RTKLIB_DIR}/rcv/ublox.c
    ${RTKLIB_DIR}/rcv/crescent.c
    ${RTKLIB_DIR}/rcv/skytraq.c
    ${RTKLIB_DIR}/rcv/javad.c
    ${RTKLIB_DIR}/rcv/nvs.c
    ${RTKLIB_DIR}/rcv/binex.c
    ${RTKLIB_DIR}/rcv/rt17.c
    ${RTKLIB_DIR}/rcv/septentrio.c
    ${RTKLIB_DIR}/rcv/swiftnav.c
    ${RTKLIB_DIR}/rcv/unicore.c
    ${RTKLIB_DIR}/rcv/comnav.c
)

target_include_directories(rtkengine PRIVATE
    ${RTKLIB_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_definitions(rtkengine PRIVATE
    ENAGLO
    ENAGAL
    ENAQZS
    ENACMP
    ENAIRN
    NFREQ=3
    NEXOBS=3
    TRACE
    SVR_REUSEADDR
)

target_compile_options(rtkengine PRIVATE
    -ffunction-sections
    -fdata-sections
)

target_link_options(rtkengine PRIVATE
    -Wl,--gc-sections
)

find_library(log-lib log)
target_link_libraries(rtkengine ${log-lib})
