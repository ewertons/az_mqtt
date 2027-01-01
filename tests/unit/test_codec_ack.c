// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

/**
 * @file test_codec_ack.c
 * @brief Decoders of az_mqttv3 / az_mqttv5 (AZ_MQTT_TEST_VERSION): acknowledgements, PUBLISH,
 * CONNACK, SUBACK.
 */

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <cmocka.h>

#if AZ_MQTT_TEST_VERSION == 5
#include <az_mqtt5/az_mqtt5_codec.h>
#define _ACK_DATA az_mqtt5_ack_data
#define _DECODE_ACK az_mqtt5_codec_decode_ack
#else
#include <az_mqtt3/az_mqtt3_codec.h>
#define _ACK_DATA az_mqtt3_ack_data
#define _DECODE_ACK az_mqtt3_codec_decode_ack
#endif

static void a_decoded_ack_has_status_ok(void** state)
{
  (void)state;
  uint8_t body[] = { 0x12, 0x34 }; // PUBACK body: packet identifier only.
  _ACK_DATA ack;
  memset(&ack, 0xA5, sizeof(ack)); // Garbage, as a caller's uninitialized variable.
#if AZ_MQTT_TEST_VERSION == 5
  ack.user_properties = NULL;
  ack.user_property_capacity = 0;
#endif
  assert_int_equal(_DECODE_ACK(AZ_SPAN_FROM_BUFFER(body), &ack), AZ_OK);
  assert_int_equal(ack.packet_id, 0x1234);
  assert_int_equal(ack.status, AZ_OK);
}

static void a_publish_with_qos_3_is_malformed(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  uint8_t body[] = { 0x00, 0x01, 't', 0x00, 0x09, 0x00 }; // Topic, packet id, no properties.
  az_mqtt5_publish_data publish;
  memset(&publish, 0, sizeof(publish));
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x06, &publish),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x04, &publish), AZ_OK);
#else
  uint8_t body[] = { 0x00, 0x01, 't', 0x00, 0x09 }; // Topic, packet id.
  az_mqtt3_publish_data publish;
  assert_int_equal(
      az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x06, &publish),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x04, &publish), AZ_OK);
#endif
  assert_int_equal(publish.qos, AZ_MQTT_QOS_EXACTLY_ONCE);
}

static void a_qos1_publish_with_packet_id_0_is_malformed(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  uint8_t body[] = { 0x00, 0x01, 't', 0x00, 0x00, 0x00 }; // Topic, packet id 0, no properties.
  az_mqtt5_publish_data publish;
  memset(&publish, 0, sizeof(publish));
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x02, &publish),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
#else
  uint8_t body[] = { 0x00, 0x01, 't', 0x00, 0x00 }; // Topic, packet id 0.
  az_mqtt3_publish_data publish;
  assert_int_equal(
      az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x02, &publish),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
#endif
}

static void acknowledgements_with_packet_id_0_are_malformed(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  uint8_t ack[] = { 0x00, 0x00 };
  uint8_t sub[] = { 0x00, 0x00, 0x00, 0x00 }; // Packet id 0, no properties, one reason code.
  az_mqtt5_ack_data a;
  memset(&a, 0, sizeof(a));
  az_mqtt5_suback_data b;
  memset(&b, 0, sizeof(b));
  assert_int_equal(
      az_mqtt5_codec_decode_ack(AZ_SPAN_FROM_BUFFER(ack), &a), AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(
      az_mqtt5_codec_decode_suback(AZ_SPAN_FROM_BUFFER(sub), &b), AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(
      az_mqtt5_codec_decode_unsuback(AZ_SPAN_FROM_BUFFER(sub), &b), AZ_MQTT_ERROR_MALFORMED_PACKET);
#else
  uint8_t ack[] = { 0x00, 0x00 }; // PUBACK, PUBREC, PUBREL, PUBCOMP, UNSUBACK.
  uint8_t sub[] = { 0x00, 0x00, 0x00 };
  az_mqtt3_ack_data a;
  az_mqtt3_suback_data b;
  assert_int_equal(
      az_mqtt3_codec_decode_ack(AZ_SPAN_FROM_BUFFER(ack), &a), AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(
      az_mqtt3_codec_decode_suback(AZ_SPAN_FROM_BUFFER(sub), &b), AZ_MQTT_ERROR_MALFORMED_PACKET);
#endif
}

/** @brief Decode a CONNACK with acknowledge flags @p flags and code @p code. */
static az_result _decode_connack(uint8_t flags, uint8_t code)
{
#if AZ_MQTT_TEST_VERSION == 5
  uint8_t body[] = { flags, code, 0x00 }; // No properties.
  az_mqtt5_connack_data connack;
  memset(&connack, 0, sizeof(connack));
  return az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(body), &connack);
#else
  uint8_t body[] = { flags, code };
  az_mqtt3_connack_data connack;
  return az_mqtt3_codec_decode_connack(AZ_SPAN_FROM_BUFFER(body), &connack);
#endif
}

static void connack_flags_and_codes_are_checked(void** state)
{
  (void)state;
  assert_int_equal(_decode_connack(0x00, 0x00), AZ_OK);
  assert_int_equal(_decode_connack(0x01, 0x00), AZ_OK); // Session present.
  assert_int_equal(_decode_connack(0x02, 0x00), AZ_MQTT_ERROR_MALFORMED_PACKET); // Reserved bit.
  assert_int_equal(_decode_connack(0x80, 0x00), AZ_MQTT_ERROR_MALFORMED_PACKET);
#if AZ_MQTT_TEST_VERSION == 5
  assert_int_equal(_decode_connack(0x00, 0x87), AZ_OK); // Not authorized.
  assert_int_equal(_decode_connack(0x00, 0x01), AZ_MQTT_ERROR_PROTOCOL); // Not a CONNACK code.
  assert_int_equal(_decode_connack(0x00, 0x8B), AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(_decode_connack(0x01, 0x87), AZ_MQTT_ERROR_MALFORMED_PACKET);
#else
  assert_int_equal(_decode_connack(0x00, 0x05), AZ_OK); // Not authorized.
  assert_int_equal(_decode_connack(0x01, 0x05), AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(_decode_connack(0x00, 0x06), AZ_MQTT_ERROR_MALFORMED_PACKET); // Reserved.
#endif
}

static void a_suback_without_codes_is_malformed(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  uint8_t empty[] = { 0x00, 0x01, 0x00 }; // Packet id, no properties, no reason code.
  uint8_t one[] = { 0x00, 0x01, 0x00, 0x02 };
  az_mqtt5_suback_data suback;
  memset(&suback, 0, sizeof(suback));
  assert_int_equal(
      az_mqtt5_codec_decode_suback(AZ_SPAN_FROM_BUFFER(empty), &suback),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(
      az_mqtt5_codec_decode_unsuback(AZ_SPAN_FROM_BUFFER(empty), &suback),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(az_mqtt5_codec_decode_suback(AZ_SPAN_FROM_BUFFER(one), &suback), AZ_OK);
#else
  uint8_t empty[] = { 0x00, 0x01 }; // Packet id, no return code.
  uint8_t one[] = { 0x00, 0x01, 0x02 };
  az_mqtt3_suback_data suback;
  assert_int_equal(
      az_mqtt3_codec_decode_suback(AZ_SPAN_FROM_BUFFER(empty), &suback),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(az_mqtt3_codec_decode_suback(AZ_SPAN_FROM_BUFFER(one), &suback), AZ_OK);
  assert_int_equal(az_span_size(suback.return_codes), 1);
#endif
}

#if AZ_MQTT_TEST_VERSION == 5
static void zero_valued_properties_are_protocol_errors(void** state)
{
  (void)state;
  az_mqtt5_connack_data connack;
  memset(&connack, 0, sizeof(connack));
  uint8_t receive_maximum_0[] = { 0x00, 0x00, 0x03, 0x21, 0x00, 0x00 };
  uint8_t maximum_packet_size_0[] = { 0x00, 0x00, 0x05, 0x27, 0x00, 0x00, 0x00, 0x00 };
  assert_int_equal(
      az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(receive_maximum_0), &connack),
      AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(maximum_packet_size_0), &connack),
      AZ_MQTT_ERROR_PROTOCOL);

  az_mqtt5_publish_data publish;
  memset(&publish, 0, sizeof(publish));
  uint8_t topic_alias_0[] = { 0x00, 0x01, 't', 0x03, 0x23, 0x00, 0x00 };
  uint8_t subscription_identifier_0[] = { 0x00, 0x01, 't', 0x02, 0x0B, 0x00 };
  uint8_t topic_alias_1[] = { 0x00, 0x01, 't', 0x03, 0x23, 0x00, 0x01 };
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(topic_alias_0), 0x00, &publish),
      AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(subscription_identifier_0), 0x00, &publish),
      AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(topic_alias_1), 0x00, &publish), AZ_OK);
  assert_int_equal(publish.topic_alias, 1);
}

static void one_byte_flag_properties_must_be_0_or_1(void** state)
{
  (void)state;
  // CONNACK: Maximum QoS; Retain, Wildcard, Subscription Identifier, Shared Subscription Available.
  uint8_t const ids[] = { 0x24, 0x25, 0x28, 0x29, 0x2A };
  for (size_t i = 0; i < sizeof(ids); i++)
  {
    az_mqtt5_connack_data connack;
    memset(&connack, 0, sizeof(connack));
    uint8_t one[] = { 0x00, 0x00, 0x02, ids[i], 0x01 };
    uint8_t two[] = { 0x00, 0x00, 0x02, ids[i], 0x02 };
    assert_int_equal(az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(one), &connack), AZ_OK);
    assert_int_equal(
        az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(two), &connack), AZ_MQTT_ERROR_PROTOCOL);
  }
  // PUBLISH: Payload Format Indicator.
  az_mqtt5_publish_data publish;
  memset(&publish, 0, sizeof(publish));
  uint8_t utf8[] = { 0x00, 0x01, 't', 0x02, 0x01, 0x01 };
  uint8_t two[] = { 0x00, 0x01, 't', 0x02, 0x01, 0x02 };
  assert_int_equal(az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(utf8), 0x00, &publish), AZ_OK);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(two), 0x00, &publish),
      AZ_MQTT_ERROR_PROTOCOL);
}

static void single_use_properties_must_not_repeat(void** state)
{
  (void)state;
  az_mqtt5_connack_data connack;
  memset(&connack, 0, sizeof(connack));
  uint8_t two_receive_maximum[] = { 0x00, 0x00, 0x06, 0x21, 0x00, 0x05, 0x21, 0x00, 0x05 };
  assert_int_equal(
      az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(two_receive_maximum), &connack),
      AZ_MQTT_ERROR_PROTOCOL);

  az_mqtt5_publish_data publish;
  memset(&publish, 0, sizeof(publish));
  uint8_t two_topic_alias[] = { 0x00, 0x01, 't', 0x06, 0x23, 0x00, 0x01, 0x23, 0x00, 0x01 };
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(two_topic_alias), 0x00, &publish),
      AZ_MQTT_ERROR_PROTOCOL);
  // User Property and Subscription Identifier may repeat.
  uint8_t repeatable[] = { 0x00, 0x01, 't', 0x0E, 0x26, 0x00, 0x01, 'k', 0x00, 0x01, 'v', 0x26,
                           0x00, 0x01, 'k', 0x00, 0x01, 'v' };
  uint8_t two_subscription_ids[] = { 0x00, 0x01, 't', 0x04, 0x0B, 0x01, 0x0B, 0x02 };
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(repeatable), 0x00, &publish), AZ_OK);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(two_subscription_ids), 0x00, &publish),
      AZ_OK);

  az_mqtt5_ack_data ack;
  memset(&ack, 0, sizeof(ack));
  uint8_t two_reason_strings[]
      = { 0x00, 0x01, 0x00, 0x08, 0x1F, 0x00, 0x01, 'a', 0x1F, 0x00, 0x01, 'b' };
  assert_int_equal(
      az_mqtt5_codec_decode_ack(AZ_SPAN_FROM_BUFFER(two_reason_strings), &ack),
      AZ_MQTT_ERROR_PROTOCOL);

  // SUBACK / UNSUBACK: packet id, properties, one reason code.
  az_mqtt5_suback_data suback;
  memset(&suback, 0, sizeof(suback));
  uint8_t sub[] = { 0x00, 0x01, 0x08, 0x1F, 0x00, 0x01, 'a', 0x1F, 0x00, 0x01, 'b', 0x00 };
  assert_int_equal(
      az_mqtt5_codec_decode_suback(AZ_SPAN_FROM_BUFFER(sub), &suback), AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_unsuback(AZ_SPAN_FROM_BUFFER(sub), &suback), AZ_MQTT_ERROR_PROTOCOL);

  // DISCONNECT and AUTH: reason code, properties.
  uint8_t reason_then_two[] = { 0x00, 0x08, 0x1F, 0x00, 0x01, 'a', 0x1F, 0x00, 0x01, 'b' };
  az_mqtt5_disconnect_data disconnect;
  memset(&disconnect, 0, sizeof(disconnect));
  assert_int_equal(
      az_mqtt5_codec_decode_disconnect(AZ_SPAN_FROM_BUFFER(reason_then_two), &disconnect),
      AZ_MQTT_ERROR_PROTOCOL);
  az_mqtt5_auth_data auth;
  memset(&auth, 0, sizeof(auth));
  reason_then_two[0] = 0x18; // Continue authentication.
  assert_int_equal(
      az_mqtt5_codec_decode_auth(AZ_SPAN_FROM_BUFFER(reason_then_two), &auth),
      AZ_MQTT_ERROR_PROTOCOL);
}

static void nothing_may_follow_the_properties(void** state)
{
  (void)state;
  az_mqtt5_connack_data connack;
  memset(&connack, 0, sizeof(connack));
  uint8_t connack_no_properties[] = { 0x00, 0x00 }; // Property Length is mandatory.
  uint8_t connack_trailing[] = { 0x00, 0x00, 0x00, 0xFF };
  assert_true(az_result_failed(
      az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(connack_no_properties), &connack)));
  assert_int_equal(
      az_mqtt5_codec_decode_connack(AZ_SPAN_FROM_BUFFER(connack_trailing), &connack),
      AZ_MQTT_ERROR_MALFORMED_PACKET);

  az_mqtt5_ack_data ack;
  memset(&ack, 0, sizeof(ack));
  uint8_t ack_reason_only[] = { 0x00, 0x01, 0x10 }; // Properties may be omitted here.
  uint8_t ack_trailing[] = { 0x00, 0x01, 0x10, 0x00, 0xFF };
  assert_int_equal(az_mqtt5_codec_decode_ack(AZ_SPAN_FROM_BUFFER(ack_reason_only), &ack), AZ_OK);
  assert_int_equal(
      az_mqtt5_codec_decode_ack(AZ_SPAN_FROM_BUFFER(ack_trailing), &ack),
      AZ_MQTT_ERROR_MALFORMED_PACKET);

  uint8_t trailing[] = { 0x00, 0x00, 0xFF }; // Reason, empty properties, one more byte.
  az_mqtt5_disconnect_data disconnect;
  memset(&disconnect, 0, sizeof(disconnect));
  assert_int_equal(
      az_mqtt5_codec_decode_disconnect(AZ_SPAN_FROM_BUFFER(trailing), &disconnect),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  az_mqtt5_auth_data auth;
  memset(&auth, 0, sizeof(auth));
  trailing[0] = 0x18; // Continue authentication.
  assert_int_equal(
      az_mqtt5_codec_decode_auth(AZ_SPAN_FROM_BUFFER(trailing), &auth),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
}
#endif

static void a_qos0_publish_with_dup_is_malformed(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  uint8_t body[] = { 0x00, 0x01, 't', 0x00 }; // Topic, no properties.
  az_mqtt5_publish_data p;
  memset(&p, 0, sizeof(p));
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x08, &p),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x00, &p), AZ_OK);
#else
  uint8_t body[] = { 0x00, 0x01, 't' };
  az_mqtt3_publish_data p;
  assert_int_equal(
      az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x08, &p),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(body), 0x00, &p), AZ_OK);
#endif
}

#if AZ_MQTT_TEST_VERSION == 5
#define _V(name) az_mqtt5_##name
#else
#define _V(name) az_mqtt3_##name
#endif

#if AZ_MQTT_TEST_VERSION == 5
/** @brief az_mqtt5_codec_encode_subscribe() of @p count Topic Filters, with no properties. */
static az_result _codec_encode_subscribe(
    az_span* dest,
    az_mqtt5_subscription const* subs,
    int32_t count,
    uint16_t packet_id)
{
  az_mqtt5_subscribe_options options = az_mqtt5_subscribe_options_default();
  options.subscriptions = subs;
  options.subscription_count = count;
  return az_mqtt5_codec_encode_subscribe(dest, &options, packet_id);
}
#else
#define _codec_encode_subscribe az_mqtt3_codec_encode_subscribe
#endif

static void topics_and_filters_are_checked_when_encoding(void** state)
{
  (void)state;
  uint8_t buf[256];
  az_span dest = AZ_SPAN_FROM_BUFFER(buf);

  _V(subscription) sub;
  memset(&sub, 0, sizeof(sub));
  sub.topic_filter = AZ_SPAN_EMPTY;
  assert_int_equal(_codec_encode_subscribe(&dest, &sub, 1, 1), AZ_ERROR_ARG);
  az_span const empty_filter = AZ_SPAN_EMPTY;
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(_V(codec_encode_unsubscribe)(&dest, &empty_filter, 1, 1), AZ_ERROR_ARG);

  // 4.7.1: '+' fills a whole level; '#' fills the last level.
  static char const* const bad_filters[]
      = { "a+", "+a", "a/+b", "#a", "a#", "a/#/b", "#/", "a/b#" };
  static char const* const good_filters[] = { "+", "#", "a/+", "+/b", "a/+/b", "a/#", "+/+", "/#" };
  for (size_t i = 0; i < 2 * sizeof(bad_filters) / sizeof(bad_filters[0]); i++)
  {
    bool const good = (i & 1) != 0;
    char const* const text = good ? good_filters[i / 2] : bad_filters[i / 2];
    az_result const expected = good ? AZ_OK : AZ_ERROR_ARG;
    sub.topic_filter = az_span_create_from_str((char*)(uintptr_t)text);
    dest = AZ_SPAN_FROM_BUFFER(buf);
    assert_int_equal(_codec_encode_subscribe(&dest, &sub, 1, 1), expected);
    dest = AZ_SPAN_FROM_BUFFER(buf);
    assert_int_equal(_V(codec_encode_unsubscribe)(&dest, &sub.topic_filter, 1, 1), expected);
  }

  // PUBLISH: a Topic Name has no wildcards and, but for an MQTT 5 Topic Alias, is not empty.
  _V(publish_options) to = _V(publish_options_default)();
  static char const* const bad_names[] = { "", "a/+", "a/#" };
  for (size_t i = 0; i < sizeof(bad_names) / sizeof(bad_names[0]); i++)
  {
    to.topic = az_span_create_from_str((char*)(uintptr_t)bad_names[i]);
    dest = AZ_SPAN_FROM_BUFFER(buf);
    assert_int_equal(_V(codec_encode_publish)(&dest, &to, 0), AZ_ERROR_ARG);
  }
  to.topic = AZ_SPAN_FROM_STR("a/b");
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(_V(codec_encode_publish)(&dest, &to, 0), AZ_OK);
#if AZ_MQTT_TEST_VERSION == 5
  to.topic = AZ_SPAN_EMPTY;
  to.topic_alias = 1;
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(az_mqtt5_codec_encode_publish(&dest, &to, 0), AZ_OK);
#endif

  _V(will_options) will;
  memset(&will, 0, sizeof(will));
  will.topic = AZ_SPAN_FROM_STR("will/#");
  _V(connect_options) connect = _V(connect_options_default)();
  connect.client_id = AZ_SPAN_FROM_STR("c");
  connect.will = &will;
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(_V(codec_encode_connect)(&dest, &connect), AZ_ERROR_ARG);
  will.topic = AZ_SPAN_FROM_STR("will");
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(_V(codec_encode_connect)(&dest, &connect), AZ_OK);
#if AZ_MQTT_TEST_VERSION == 5
  will.response_topic = AZ_SPAN_FROM_STR("reply/#");
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(az_mqtt5_codec_encode_connect(&dest, &connect), AZ_ERROR_ARG);
  will.response_topic = AZ_SPAN_FROM_STR("reply");
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(az_mqtt5_codec_encode_connect(&dest, &connect), AZ_OK);
#endif

#if AZ_MQTT_TEST_VERSION == 5
  az_mqtt5_publish_options publish = az_mqtt5_publish_options_default();
  publish.topic = AZ_SPAN_FROM_STR("t");
  publish.response_topic = AZ_SPAN_FROM_STR("reply/+");
  dest = AZ_SPAN_FROM_BUFFER(buf);
  assert_int_equal(az_mqtt5_codec_encode_publish(&dest, &publish, 0), AZ_ERROR_ARG);

  // Received: Response Topic must be a non-empty Topic Name.
  az_mqtt5_publish_data p;
  memset(&p, 0, sizeof(p));
  uint8_t empty_response[] = { 0x00, 0x01, 't', 0x03, 0x08, 0x00, 0x00 };
  uint8_t wildcard_response[] = { 0x00, 0x01, 't', 0x04, 0x08, 0x00, 0x01, '#' };
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(empty_response), 0x00, &p),
      AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(wildcard_response), 0x00, &p),
      AZ_MQTT_ERROR_PROTOCOL);
#endif
}

/** @brief Encode CONNECT with a Will of @p qos; on success, @p flags gets the Connect Flags. */
static az_result _encode_connect_will_qos(az_mqtt_qos qos, uint8_t* flags)
{
  uint8_t buf[64] = { 0 };
  az_span dest = AZ_SPAN_FROM_BUFFER(buf);
  _V(will_options) will;
  memset(&will, 0, sizeof(will));
  will.topic = AZ_SPAN_FROM_STR("w");
  will.qos = qos;
  _V(connect_options) connect = _V(connect_options_default)();
  connect.client_id = AZ_SPAN_FROM_STR("c");
  connect.will = &will;
  az_result const rc = _V(codec_encode_connect)(&dest, &connect);
  if (az_result_failed(rc))
  {
    assert_int_equal(az_span_size(dest), sizeof(buf)); // Refused before writing.
  }
  *flags = buf[9]; // Type, Remaining Length, "MQTT", Protocol Level, then Connect Flags.
  return rc;
}

static void a_will_qos_over_2_is_refused(void** state)
{
  (void)state;
  uint8_t flags = 0;
  assert_int_equal(_encode_connect_will_qos(AZ_MQTT_QOS_EXACTLY_ONCE, &flags), AZ_OK);
  assert_int_equal(flags & 0x3C, 0x14); // Will Flag, Will QoS 2; no Will Retain.
  assert_int_equal(_encode_connect_will_qos((az_mqtt_qos)3, &flags), AZ_ERROR_ARG);
  // 4 would have set Will Retain, 16 User Name.
  assert_int_equal(_encode_connect_will_qos((az_mqtt_qos)4, &flags), AZ_ERROR_ARG);
  assert_int_equal(_encode_connect_will_qos((az_mqtt_qos)16, &flags), AZ_ERROR_ARG);
}

/** @brief Encode PUBLISH of @p qos; on success, @p first_byte gets the first byte of the packet. */
static az_result _encode_publish_qos(az_mqtt_qos qos, uint8_t* first_byte)
{
  uint8_t buf[64] = { 0 };
  az_span dest = AZ_SPAN_FROM_BUFFER(buf);
  _V(publish_options) publish = _V(publish_options_default)();
  publish.topic = AZ_SPAN_FROM_STR("t");
  publish.qos = qos;
  az_result const rc = _V(codec_encode_publish)(&dest, &publish, 1);
  if (az_result_failed(rc))
  {
    assert_int_equal(az_span_size(dest), sizeof(buf)); // Refused before writing.
  }
  *first_byte = buf[0];
  return rc;
}

static void a_publish_qos_over_2_is_refused(void** state)
{
  (void)state;
  uint8_t first_byte = 0;
  for (uint32_t qos = 0; qos <= 2; qos++)
  {
    assert_int_equal(_encode_publish_qos((az_mqtt_qos)qos, &first_byte), AZ_OK);
    assert_int_equal(first_byte, 0x30 | (qos << 1));
  }
  assert_int_equal(_encode_publish_qos((az_mqtt_qos)3, &first_byte), AZ_ERROR_ARG);
  // 4 would have set DUP, 8 the packet type; 256 truncates to QoS 0.
  assert_int_equal(_encode_publish_qos((az_mqtt_qos)4, &first_byte), AZ_ERROR_ARG);
  assert_int_equal(_encode_publish_qos((az_mqtt_qos)8, &first_byte), AZ_ERROR_ARG);
  assert_int_equal(_encode_publish_qos((az_mqtt_qos)256, &first_byte), AZ_ERROR_ARG);
}

/** @brief Encode SUBSCRIBE; on success, @p options gets the last Subscription Options. */
static az_result _encode_subscribe(_V(subscription) const* subs, int32_t count, uint8_t* options)
{
  uint8_t buf[64];
  az_span dest = AZ_SPAN_FROM_BUFFER(buf);
  az_result const rc = _codec_encode_subscribe(&dest, subs, count, 1);
  if (az_result_failed(rc))
  {
    assert_int_equal(az_span_size(dest), sizeof(buf)); // Refused before writing.
  }
  else
  {
    *options = buf[sizeof(buf) - az_span_size(dest) - 1];
  }
  return rc;
}

static void subscription_options_out_of_range_are_refused(void** state)
{
  (void)state;
  _V(subscription) subs[2];
  memset(subs, 0, sizeof(subs));
  subs[0].topic_filter = AZ_SPAN_FROM_STR("a");
  subs[1].topic_filter = AZ_SPAN_FROM_STR("b");
  uint8_t options = 0xFF;
  for (uint32_t qos = 0; qos <= 2; qos++)
  {
    subs[1].qos = (az_mqtt_qos)qos;
    assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_OK);
    assert_int_equal(options, qos);
  }
  // Any subscription out of range refuses the whole packet.
  subs[1].qos = (az_mqtt_qos)3;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_ERROR_ARG);
  subs[1].qos = (az_mqtt_qos)4;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_ERROR_ARG);
  subs[1].qos = AZ_MQTT_QOS_AT_LEAST_ONCE;

#if AZ_MQTT_TEST_VERSION == 5
  subs[1].retain_handling = AZ_MQTT5_RETAIN_HANDLING_DO_NOT_SEND;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_OK);
  assert_int_equal(options, 0x21);
  subs[1].retain_handling = (az_mqtt5_retain_handling)3;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_ERROR_ARG);
  subs[1].retain_handling = (az_mqtt5_retain_handling)4; // Would set reserved bit 6.
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_ERROR_ARG);
  subs[1].retain_handling = AZ_MQTT5_RETAIN_HANDLING_SEND_AT_SUBSCRIBE;

  // No Local on a Shared Subscription.
  subs[1].no_local = true;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_OK);
  assert_int_equal(options, 0x05);
  subs[1].topic_filter = AZ_SPAN_FROM_STR("$share/g/b");
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_ERROR_ARG);
  subs[1].no_local = false;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_OK);
  subs[1].topic_filter = AZ_SPAN_FROM_STR("$shared/b"); // Not a Shared Subscription.
  subs[1].no_local = true;
  assert_int_equal(_encode_subscribe(subs, 2, &options), AZ_OK);
#endif
}

#if AZ_MQTT_TEST_VERSION == 5
static void a_subscription_identifier_is_encoded_in_range(void** state)
{
  (void)state;
  az_mqtt5_subscription sub;
  memset(&sub, 0, sizeof(sub));
  sub.topic_filter = AZ_SPAN_FROM_STR("a");
  sub.qos = AZ_MQTT_QOS_AT_LEAST_ONCE;
  az_mqtt5_subscribe_options options = az_mqtt5_subscribe_options_default();
  options.subscriptions = &sub;
  options.subscription_count = 1;
  struct
  {
    int32_t identifier;
    uint8_t expected[16];
    int32_t expected_size;
  } const cases[] = {
    // Fixed header, Packet ID 7, Property Length, [0x0B identifier], "a", options.
    { 0, { 0x82, 0x07, 0x00, 0x07, 0x00, 0x00, 0x01, 'a', 0x01 }, 9 },
    { 1, { 0x82, 0x09, 0x00, 0x07, 0x02, 0x0B, 0x01, 0x00, 0x01, 'a', 0x01 }, 11 },
    { 268435455,
      { 0x82, 0x0C, 0x00, 0x07, 0x05, 0x0B, 0xFF, 0xFF, 0xFF, 0x7F, 0x00, 0x01, 'a', 0x01 },
      14 },
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
  {
    uint8_t buf[32];
    az_span dest = AZ_SPAN_FROM_BUFFER(buf);
    options.subscription_identifier = cases[i].identifier;
    assert_int_equal(az_mqtt5_codec_encode_subscribe(&dest, &options, 7), AZ_OK);
    assert_int_equal((int32_t)sizeof(buf) - az_span_size(dest), cases[i].expected_size);
    assert_memory_equal(buf, cases[i].expected, (size_t)cases[i].expected_size);
  }

  // 0 is a Protocol Error on the wire (it means "none" here); above 268,435,455 is not a VBI.
  int32_t const out_of_range[] = { -1, 268435456, INT32_MAX };
  for (size_t i = 0; i < sizeof(out_of_range) / sizeof(out_of_range[0]); i++)
  {
    uint8_t buf[32];
    az_span dest = AZ_SPAN_FROM_BUFFER(buf);
    options.subscription_identifier = out_of_range[i];
    assert_int_equal(az_mqtt5_codec_encode_subscribe(&dest, &options, 7), AZ_ERROR_ARG);
    assert_int_equal(az_span_size(dest), sizeof(buf));
  }
}

static void authentication_data_needs_a_method(void** state)
{
  (void)state;
  uint8_t buf[64];
  az_span dest = AZ_SPAN_FROM_BUFFER(buf);
  az_mqtt5_connect_options connect = az_mqtt5_connect_options_default();
  connect.client_id = AZ_SPAN_FROM_STR("c");
  connect.authentication_data = AZ_SPAN_FROM_STR("d");
  assert_int_equal(az_mqtt5_codec_encode_connect(&dest, &connect), AZ_ERROR_ARG);
  assert_int_equal(az_span_size(dest), sizeof(buf));
  connect.authentication_method = AZ_SPAN_FROM_STR("m");
  assert_int_equal(az_mqtt5_codec_encode_connect(&dest, &connect), AZ_OK);
  dest = AZ_SPAN_FROM_BUFFER(buf);
  connect.authentication_data = AZ_SPAN_EMPTY;
  assert_int_equal(az_mqtt5_codec_encode_connect(&dest, &connect), AZ_OK);

  // AUTH: only Success may go without Properties, hence without a Method.
  az_span const m = AZ_SPAN_FROM_STR("m");
  az_span const d = AZ_SPAN_FROM_STR("d");
  struct
  {
    az_mqtt5_reason_code reason;
    az_span method;
    az_span data;
    az_result expected;
  } const cases[] = {
    { AZ_MQTT5_REASON_SUCCESS, AZ_SPAN_EMPTY, AZ_SPAN_EMPTY, AZ_OK },
    { AZ_MQTT5_REASON_SUCCESS, AZ_SPAN_EMPTY, d, AZ_ERROR_ARG },
    { AZ_MQTT5_REASON_CONTINUE_AUTHENTICATION, AZ_SPAN_EMPTY, AZ_SPAN_EMPTY, AZ_ERROR_ARG },
    { AZ_MQTT5_REASON_RE_AUTHENTICATE, AZ_SPAN_EMPTY, d, AZ_ERROR_ARG },
    { AZ_MQTT5_REASON_CONTINUE_AUTHENTICATION, m, AZ_SPAN_EMPTY, AZ_OK },
    { AZ_MQTT5_REASON_CONTINUE_AUTHENTICATION, m, d, AZ_OK },
    { AZ_MQTT5_REASON_SUCCESS, m, d, AZ_OK },
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
  {
    dest = AZ_SPAN_FROM_BUFFER(buf);
    assert_int_equal(
        az_mqtt5_codec_encode_auth(&dest, cases[i].reason, cases[i].method, cases[i].data),
        cases[i].expected);
    if (cases[i].expected != AZ_OK)
    {
      assert_int_equal(az_span_size(dest), sizeof(buf));
    }
  }
}

static void auth_reason_codes_are_checked(void** state)
{
  (void)state;
  uint8_t buf[64];
  az_span const m = AZ_SPAN_FROM_STR("m");
  for (int32_t code = 0; code <= 0xFF; code++)
  {
    bool const valid = code == AZ_MQTT5_REASON_SUCCESS
        || code == AZ_MQTT5_REASON_CONTINUE_AUTHENTICATION
        || code == AZ_MQTT5_REASON_RE_AUTHENTICATE;
    az_span dest = AZ_SPAN_FROM_BUFFER(buf);
    assert_int_equal(
        az_mqtt5_codec_encode_auth(&dest, (az_mqtt5_reason_code)code, m, AZ_SPAN_EMPTY),
        valid ? AZ_OK : AZ_ERROR_ARG);
    if (valid)
    {
      assert_int_equal(buf[2], code);
    }
    else
    {
      assert_int_equal(az_span_size(dest), sizeof(buf));
    }
  }
}
#endif

static void topic_names_are_checked(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  az_mqtt5_publish_data p;
  memset(&p, 0, sizeof(p));
  uint8_t empty_no_alias[] = { 0x00, 0x00, 0x00 };
  uint8_t empty_alias_1[] = { 0x00, 0x00, 0x03, 0x23, 0x00, 0x01 };
  uint8_t wildcard[] = { 0x00, 0x03, 'a', '/', '#', 0x00 };
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(empty_no_alias), 0x00, &p),
      AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(empty_alias_1), 0x00, &p), AZ_OK);
  assert_int_equal(
      az_mqtt5_codec_decode_publish(AZ_SPAN_FROM_BUFFER(wildcard), 0x00, &p),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
#else
  az_mqtt3_publish_data p;
  uint8_t empty[] = { 0x00, 0x00 };
  uint8_t wildcard[] = { 0x00, 0x03, 'a', '/', '+' };
  assert_int_equal(
      az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(empty), 0x00, &p),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
  assert_int_equal(
      az_mqtt3_codec_decode_publish(AZ_SPAN_FROM_BUFFER(wildcard), 0x00, &p),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
#endif
}

static void subscribe_acknowledgement_codes_are_checked(void** state)
{
  (void)state;
#if AZ_MQTT_TEST_VERSION == 5
  az_mqtt5_suback_data b;
  memset(&b, 0, sizeof(b));
  uint8_t granted_1[] = { 0x00, 0x01, 0x00, 0x01 }; // Packet id, no properties, code.
  uint8_t no_subscription[] = { 0x00, 0x01, 0x00, 0x11 };
  assert_int_equal(az_mqtt5_codec_decode_suback(AZ_SPAN_FROM_BUFFER(granted_1), &b), AZ_OK);
  assert_int_equal(
      az_mqtt5_codec_decode_unsuback(AZ_SPAN_FROM_BUFFER(granted_1), &b), AZ_MQTT_ERROR_PROTOCOL);
  assert_int_equal(
      az_mqtt5_codec_decode_unsuback(AZ_SPAN_FROM_BUFFER(no_subscription), &b), AZ_OK);
  assert_int_equal(
      az_mqtt5_codec_decode_suback(AZ_SPAN_FROM_BUFFER(no_subscription), &b),
      AZ_MQTT_ERROR_PROTOCOL);
#else
  az_mqtt3_suback_data b;
  uint8_t ok[] = { 0x00, 0x01, 0x00, 0x01, 0x02, 0x80 };
  uint8_t reserved[] = { 0x00, 0x01, 0x03 };
  assert_int_equal(az_mqtt3_codec_decode_suback(AZ_SPAN_FROM_BUFFER(ok), &b), AZ_OK);
  assert_int_equal(
      az_mqtt3_codec_decode_suback(AZ_SPAN_FROM_BUFFER(reserved), &b),
      AZ_MQTT_ERROR_MALFORMED_PACKET);
#endif
}

int main(void)
{
  const struct CMUnitTest tests[] = {
    cmocka_unit_test(a_decoded_ack_has_status_ok),
    cmocka_unit_test(a_publish_with_qos_3_is_malformed),
    cmocka_unit_test(a_qos1_publish_with_packet_id_0_is_malformed),
    cmocka_unit_test(connack_flags_and_codes_are_checked),
    cmocka_unit_test(acknowledgements_with_packet_id_0_are_malformed),
    cmocka_unit_test(subscribe_acknowledgement_codes_are_checked),
    cmocka_unit_test(topic_names_are_checked),
    cmocka_unit_test(topics_and_filters_are_checked_when_encoding),
    cmocka_unit_test(a_qos0_publish_with_dup_is_malformed),
    cmocka_unit_test(a_will_qos_over_2_is_refused),
    cmocka_unit_test(a_publish_qos_over_2_is_refused),
    cmocka_unit_test(subscription_options_out_of_range_are_refused),
#if AZ_MQTT_TEST_VERSION == 5
    cmocka_unit_test(a_subscription_identifier_is_encoded_in_range),
    cmocka_unit_test(authentication_data_needs_a_method),
    cmocka_unit_test(auth_reason_codes_are_checked),
    cmocka_unit_test(zero_valued_properties_are_protocol_errors),
    cmocka_unit_test(one_byte_flag_properties_must_be_0_or_1),
    cmocka_unit_test(single_use_properties_must_not_repeat),
    cmocka_unit_test(nothing_may_follow_the_properties),
#endif
    cmocka_unit_test(a_suback_without_codes_is_malformed),
  };
  return cmocka_run_group_tests(tests, NULL, NULL);
}
