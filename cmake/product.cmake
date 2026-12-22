# The product's name and version and the disc it plays (packaging/product.json), as sms_product.h.
set(_product_json ${CMAKE_CURRENT_LIST_DIR}/../packaging/product.json)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_product_json})
file(READ ${_product_json} _product)
string(JSON SMS_PRODUCT_NAME GET "${_product}" name)
string(JSON SMS_PRODUCT_VERSION GET "${_product}" version)
string(JSON SMS_DISC_ID GET "${_product}" disc id)
string(JSON SMS_DISC_REVISION GET "${_product}" disc revision)
string(JSON SMS_DISC_EDITION GET "${_product}" disc edition)
string(JSON SMS_DISC_CRC32 GET "${_product}" disc crc32)
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/product/sms_product.h CONTENT [[
#define SMS_PRODUCT_NAME "@SMS_PRODUCT_NAME@"
#define SMS_PRODUCT_VERSION "@SMS_PRODUCT_VERSION@"
#define SMS_DISC_ID "@SMS_DISC_ID@"
#define SMS_DISC_REVISION @SMS_DISC_REVISION@
#define SMS_DISC_EDITION "@SMS_DISC_EDITION@"
#define SMS_DISC_CRC32 "@SMS_DISC_CRC32@"
]] @ONLY)
