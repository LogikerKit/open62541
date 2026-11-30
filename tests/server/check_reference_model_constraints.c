/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "server/ua_server_internal.h"
#include "test_helpers.h"

#include <check.h>
#include <stdlib.h>

static UA_Server *server;

static void
setup(void) {
    server = UA_Server_newForUnitTest();
    ck_assert_ptr_nonnull(server);
}

static void
teardown(void) {
    UA_Server_delete(server);
}

static UA_NodeId
addObject(UA_UInt32 id, UA_NodeId parent, UA_NodeId referenceType, UA_NodeId type) {
    UA_NodeId node = UA_NODEID_NUMERIC(1, id);
    ck_assert_uint_eq(UA_Server_addObjectNode(server, node, parent, referenceType,
                                            UA_QUALIFIEDNAME(1, "Object"), type,
                                            UA_ObjectAttributes_default, NULL, NULL),
                      UA_STATUSCODE_GOOD);
    return node;
}

static UA_NodeId
addObjectType(UA_UInt32 id, UA_NodeId parent, UA_Boolean isAbstract) {
    UA_ObjectTypeAttributes attr = UA_ObjectTypeAttributes_default;
    attr.isAbstract = isAbstract;
    UA_NodeId node = UA_NODEID_NUMERIC(1, id);
    ck_assert_uint_eq(UA_Server_addObjectTypeNode(server, node, parent, UA_NS0ID(HASSUBTYPE),
                                                UA_QUALIFIEDNAME(1, "ObjectType"),
                                                attr, NULL, NULL), UA_STATUSCODE_GOOD);
    return node;
}

static UA_ExpandedNodeId
expanded(UA_NodeId id) {
    UA_ExpandedNodeId result;
    UA_ExpandedNodeId_init(&result);
    result.nodeId = id;
    return result;
}

static UA_StatusCode
linkNodes(UA_NodeId source, UA_NodeId referenceType, UA_NodeId target, UA_Boolean forward) {
    return UA_Server_addReference(server, source, referenceType, expanded(target), forward);
}

START_TEST(ReferenceCardinality) {
    UA_NodeId type = addObjectType(60001, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_NodeId object = addObject(60002, UA_NS0ID(OBJECTSFOLDER), UA_NS0ID(ORGANIZES), type);
    ck_assert_uint_eq(linkNodes(object, UA_NS0ID(HASTYPEDEFINITION), UA_NS0ID(FOLDERTYPE), true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(UA_Server_deleteReference(server, type, UA_NS0ID(HASTYPEDEFINITION),
                                                false, expanded(object), false),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(object, UA_NS0ID(HASTYPEDEFINITION), type, true),
                      UA_STATUSCODE_GOOD);

    ck_assert_uint_eq(linkNodes(UA_NS0ID(HASPROPERTY), UA_NS0ID(HASSUBTYPE),
                               UA_NS0ID(HASCOMPONENT), false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(UA_NS0ID(AGGREGATES), UA_NS0ID(HASSUBTYPE),
                               UA_NS0ID(HASPROPERTY), true),
                      UA_STATUSCODE_BADDUPLICATEREFERENCENOTALLOWED);
} END_TEST

START_TEST(OrganizesAndEncoding) {
    UA_NodeId object = addObject(60001, UA_NS0ID(OBJECTSFOLDER),
                                 UA_NS0ID(ORGANIZES), UA_NS0ID(BASEOBJECTTYPE));
    UA_NodeId type = addObjectType(60002, UA_NS0ID(BASEOBJECTTYPE), false);
    ck_assert_uint_eq(linkNodes(type, UA_NS0ID(ORGANIZES), object, true), UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(object, UA_NS0ID(ORGANIZES), UA_NS0ID(INT32), false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    UA_NodeId variable = UA_NODEID_NUMERIC(1, 60005);
    ck_assert_uint_eq(UA_Server_addVariableNode(server, variable, object,
                                               UA_NS0ID(HASCOMPONENT),
                                               UA_QUALIFIEDNAME(1, "Variable"),
                                               UA_NS0ID(BASEDATAVARIABLETYPE),
                                               UA_VariableAttributes_default, NULL, NULL),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(UA_Server_addObjectNode(server, UA_NODEID_NUMERIC(1, 60006), variable,
                                            UA_NS0ID(ORGANIZES), UA_QUALIFIEDNAME(1, "Object"),
                                            UA_NS0ID(BASEOBJECTTYPE),
                                            UA_ObjectAttributes_default, NULL, NULL),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);

    UA_NodeId encoding = addObject(60003, UA_NS0ID(OBJECTSFOLDER),
                                   UA_NS0ID(ORGANIZES), UA_NS0ID(DATATYPEENCODINGTYPE));
    UA_NodeId structure = UA_NODEID_NUMERIC(1, 60004);
    ck_assert_uint_eq(UA_Server_addDataTypeNode(server, structure, UA_NS0ID(STRUCTURE),
                                              UA_NS0ID(HASSUBTYPE), UA_QUALIFIEDNAME(1, "Structure"),
                                              UA_DataTypeAttributes_default, NULL, NULL),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(encoding, UA_NS0ID(HASENCODING), structure, false),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(structure, UA_NS0ID(HASENCODING), object, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
} END_TEST

START_TEST(ModellingRuleAndInterface) {
    UA_NodeId type = addObjectType(60001, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_NodeId child = addObject(60002, type, UA_NS0ID(HASCOMPONENT), UA_NS0ID(BASEOBJECTTYPE));
    ck_assert_uint_eq(linkNodes(child, UA_NS0ID(HASMODELLINGRULE),
                               UA_NS0ID(MODELLINGRULE_MANDATORY), true), UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(UA_NS0ID(MODELLINGRULE_OPTIONAL), UA_NS0ID(HASMODELLINGRULE),
                               child, false), UA_STATUSCODE_BADREFERENCENOTALLOWED);

    UA_NodeId iface = addObjectType(60003, UA_NS0ID(BASEINTERFACETYPE), true);
    UA_NodeId other = addObjectType(60004, UA_NS0ID(BASEINTERFACETYPE), true);
    ck_assert_uint_eq(linkNodes(iface, UA_NS0ID(HASINTERFACE), type, false), UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(iface, UA_NS0ID(HASINTERFACE), other, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(type, UA_NS0ID(HASINTERFACE), UA_NS0ID(BASEINTERFACETYPE), true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
} END_TEST

#if defined(UA_ENABLE_METHODCALLS) && defined(UA_ENABLE_SUBSCRIPTIONS_EVENTS)
static UA_NodeId
addMethod(UA_UInt32 id, UA_NodeId parent) {
    UA_NodeId node = UA_NODEID_NUMERIC(1, id);
    ck_assert_uint_eq(UA_Server_addMethodNode(server, node, parent, UA_NS0ID(HASCOMPONENT),
                                            UA_QUALIFIEDNAME(1, "Method"),
                                            UA_MethodAttributes_default, NULL,
                                            0, NULL, 0, NULL, NULL, NULL), UA_STATUSCODE_GOOD);
    return node;
}

START_TEST(EventMethodDeclarations) {
    UA_NodeId type = addObjectType(60001, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_NodeId declaration = addMethod(60002, type);
    UA_NodeId nested = addObject(60003, type, UA_NS0ID(HASCOMPONENT), UA_NS0ID(BASEOBJECTTYPE));
    UA_NodeId nestedDeclaration = addMethod(60004, nested);
    UA_NodeId object = addObject(60005, UA_NS0ID(OBJECTSFOLDER),
                                 UA_NS0ID(ORGANIZES), UA_NS0ID(BASEOBJECTTYPE));
    UA_NodeId ordinaryMethod = addMethod(60006, object);
    UA_NodeId event = UA_NS0ID(BASEEVENTTYPE);
    ck_assert_uint_eq(linkNodes(declaration, UA_NS0ID(GENERATESEVENT), event, true),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(event, UA_NS0ID(ALWAYSGENERATESEVENT), nestedDeclaration, false),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(ordinaryMethod, UA_NS0ID(GENERATESEVENT), event, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(event, UA_NS0ID(ALWAYSGENERATESEVENT), ordinaryMethod, false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
} END_TEST
#endif

int main(void) {
    Suite *suite = suite_create("Reference model constraints");
    TCase *tc = tcase_create("Address space");
    tcase_add_checked_fixture(tc, setup, teardown);
    tcase_add_test(tc, ReferenceCardinality);
    tcase_add_test(tc, OrganizesAndEncoding);
    tcase_add_test(tc, ModellingRuleAndInterface);
#if defined(UA_ENABLE_METHODCALLS) && defined(UA_ENABLE_SUBSCRIPTIONS_EVENTS)
    tcase_add_test(tc, EventMethodDeclarations);
#endif
    suite_add_tcase(suite, tc);
    SRunner *runner = srunner_create(suite);
    srunner_run_all(runner, CK_NORMAL);
    int failed = srunner_ntests_failed(runner);
    srunner_free(runner);
    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
