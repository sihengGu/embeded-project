# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

set(EXTRA_COMPONENTS_DIRS $ENV{ARMINO_PATH}/../projects/media/doorbell/doorbell_service 
                          $ENV{ARMINO_PATH}/../projects/media/lcd_8080/lcd_service )

include($ENV{ARMINO_PATH}/../tools/cmake/project.cmake)
project(app)
