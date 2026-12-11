# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/../matter_wifi_soc_multi_sensor_app_demo_krasamo/cmake_gcc")
  file(MAKE_DIRECTORY "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/../matter_wifi_soc_multi_sensor_app_demo_krasamo/cmake_gcc")
endif()
file(MAKE_DIRECTORY
  "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/../matter_wifi_soc_multi_sensor_app_demo_krasamo/cmake_gcc/build"
  "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix"
  "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix/tmp"
  "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix/src/matter_wifi_soc_multi_sensor_app_demo_krasamo-stamp"
  "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix/src"
  "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix/src/matter_wifi_soc_multi_sensor_app_demo_krasamo-stamp"
)

set(configSubDirs base)
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix/src/matter_wifi_soc_multi_sensor_app_demo_krasamo-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/Users/trotti/Documents/Andres/article_matter/siwg917-firmware/matter_wifi_soc_multi_sensor_app_freertos_solution/cmake_gcc/build/matter_wifi_soc_multi_sensor_app_demo_krasamo-prefix/src/matter_wifi_soc_multi_sensor_app_demo_krasamo-stamp${cfgdir}") # cfgdir has leading slash
endif()
