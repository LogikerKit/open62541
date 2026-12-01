/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include "server/ua_server_internal.h"
#include "server/ua_services.h"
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
    UA_AddReferencesItem item;
    UA_AddReferencesItem_init(&item);
    item.sourceNodeId = source;
    item.referenceTypeId = referenceType;
    item.targetNodeId = expanded(target);
    item.isForward = forward;
    UA_AddReferencesRequest request;
    UA_AddReferencesRequest_init(&request);
    request.referencesToAdd = &item;
    request.referencesToAddSize = 1;
    UA_AddReferencesResponse response;
    UA_AddReferencesResponse_init(&response);
    lockServer(server);
    Service_AddReferences(server, &server->adminSession, &request, &response);
    unlockServer(server);
    ck_assert_uint_eq(response.responseHeader.serviceResult, UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(response.resultsSize, 1);
    UA_StatusCode status = response.results[0];
    UA_AddReferencesResponse_clear(&response);
    return status;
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

    UA_NodeId abstract = UA_NODEID_NUMERIC(1, 60007);
    UA_DataTypeAttributes attributes = UA_DataTypeAttributes_default;
    attributes.isAbstract = true;
    ck_assert_uint_eq(UA_Server_addDataTypeNode(server, abstract, UA_NS0ID(STRUCTURE),
                                              UA_NS0ID(HASSUBTYPE), UA_QUALIFIEDNAME(1, "Abstract"),
                                              attributes, NULL, NULL), UA_STATUSCODE_GOOD);
    UA_NodeId otherEncoding = addObject(60008, UA_NS0ID(OBJECTSFOLDER),
                                        UA_NS0ID(ORGANIZES), UA_NS0ID(DATATYPEENCODINGTYPE));
    ck_assert_uint_eq(linkNodes(abstract, UA_NS0ID(HASENCODING), otherEncoding, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(otherEncoding, UA_NS0ID(HASENCODING), abstract, false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(UA_Server_addReference(server, abstract, UA_NS0ID(HASENCODING),
                                            expanded(otherEncoding), true),
                      UA_STATUSCODE_GOOD);
} END_TEST

START_TEST(EncodingHasOneOwner) {
    UA_NodeId first = UA_NODEID_NUMERIC(1, 60001);
    UA_NodeId second = UA_NODEID_NUMERIC(1, 60002);
    ck_assert_uint_eq(UA_Server_addDataTypeNode(
        server, first, UA_NS0ID(STRUCTURE), UA_NS0ID(HASSUBTYPE),
        UA_QUALIFIEDNAME(1, "First"), UA_DataTypeAttributes_default, NULL, NULL),
        UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(UA_Server_addDataTypeNode(
        server, second, UA_NS0ID(STRUCTURE), UA_NS0ID(HASSUBTYPE),
        UA_QUALIFIEDNAME(1, "Second"), UA_DataTypeAttributes_default, NULL, NULL),
        UA_STATUSCODE_GOOD);

    UA_NodeId encoding = addObject(60003, UA_NS0ID(OBJECTSFOLDER),
                                   UA_NS0ID(ORGANIZES), UA_NS0ID(DATATYPEENCODINGTYPE));
    UA_NodeId otherEncoding = addObject(60004, UA_NS0ID(OBJECTSFOLDER),
                                        UA_NS0ID(ORGANIZES), UA_NS0ID(DATATYPEENCODINGTYPE));
    UA_NodeId hasEncoding = UA_NS0ID(HASENCODING);
    ck_assert_uint_eq(linkNodes(first, hasEncoding, encoding, true), UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(second, hasEncoding, encoding, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(encoding, hasEncoding, second, false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(encoding, hasEncoding, first, false),
                      UA_STATUSCODE_BADDUPLICATEREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(otherEncoding, hasEncoding, first, false),
                      UA_STATUSCODE_GOOD);

    UA_BrowseDescription browse;
    UA_BrowseDescription_init(&browse);
    browse.nodeId = encoding;
    browse.referenceTypeId = hasEncoding;
    browse.browseDirection = UA_BROWSEDIRECTION_INVERSE;
    UA_BrowseResult result = UA_Server_browse(server, 0, &browse);
    ck_assert_uint_eq(result.statusCode, UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(result.referencesSize, 1);
    ck_assert(UA_NodeId_equal(&result.references[0].nodeId.nodeId, &first));
    UA_BrowseResult_clear(&result);
} END_TEST

#ifdef UA_GENERATED_NAMESPACE_ZERO_FULL
START_TEST(PreserveLegacyNamespaceZeroEncoding) {
    UA_BrowseDescription browse;
    UA_BrowseDescription_init(&browse);
    browse.nodeId = UA_NS0ID(FILTEROPERAND);
    browse.referenceTypeId = UA_NS0ID(HASENCODING);
    browse.browseDirection = UA_BROWSEDIRECTION_FORWARD;
    UA_BrowseResult result = UA_Server_browse(server, 0, &browse);
    ck_assert_uint_eq(result.statusCode, UA_STATUSCODE_GOOD);
    UA_ExpandedNodeId binary = expanded(UA_NS0ID(FILTEROPERAND_ENCODING_DEFAULTBINARY));
    UA_Boolean found = false;
    for(size_t i = 0; i < result.referencesSize; ++i) {
        if(UA_ExpandedNodeId_equal(&result.references[i].nodeId, &binary))
            found = true;
    }
    UA_BrowseResult_clear(&result);
    ck_assert(found);

    UA_NodeId encoding = addObject(60001, UA_NS0ID(OBJECTSFOLDER),
                                   UA_NS0ID(ORGANIZES), UA_NS0ID(DATATYPEENCODINGTYPE));
    ck_assert_uint_eq(linkNodes(browse.nodeId, UA_NS0ID(HASENCODING), encoding, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
} END_TEST
#endif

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

START_TEST(AddInEndpoints) {
    UA_NodeId hostType = addObjectType(60001, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_NodeId addInType = addObjectType(60002, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_QualifiedName defaultName = UA_QUALIFIEDNAME(1, "Object");
    UA_VariableAttributes name = UA_VariableAttributes_default;
    name.dataType = UA_TYPES[UA_TYPES_QUALIFIEDNAME].typeId;
    name.valueRank = UA_VALUERANK_SCALAR;
    UA_Variant_setScalar(&name.value, &defaultName, &UA_TYPES[UA_TYPES_QUALIFIEDNAME]);
    ck_assert_uint_eq(UA_Server_addVariableNode(
        server, UA_NODEID_NULL, addInType, UA_NS0ID(HASPROPERTY),
        UA_QUALIFIEDNAME(0, "DefaultInstanceBrowseName"), UA_NS0ID(PROPERTYTYPE),
        name, NULL, NULL), UA_STATUSCODE_GOOD);

    UA_NodeId folder = UA_NS0ID(OBJECTSFOLDER);
    UA_NodeId organizes = UA_NS0ID(ORGANIZES);
    UA_NodeId host = addObject(60003, folder, organizes, hostType);
    UA_NodeId addIn = addObject(60004, folder, organizes, addInType);
    UA_NodeId declaration = addObject(60005, folder, organizes, addInType);
    UA_NodeId hasAddIn = UA_NS0ID(HASADDIN);
    ck_assert_uint_eq(linkNodes(host, hasAddIn, addIn, true), UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(declaration, hasAddIn, hostType, false),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(UA_NS0ID(INT32), hasAddIn, addIn, true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(addInType, hasAddIn, host, false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
} END_TEST

#ifdef UA_ENABLE_SUBSCRIPTIONS_EVENTS
static UA_Boolean
hasEventReference(UA_NodeId source, UA_NodeId refType, UA_NodeId target,
                  UA_BrowseDirection direction) {
    UA_BrowseDescription browse;
    UA_BrowseDescription_init(&browse);
    browse.nodeId = source;
    browse.referenceTypeId = refType;
    browse.browseDirection = direction;
    UA_BrowseResult result = UA_Server_browse(server, 0, &browse);
    ck_assert_uint_eq(result.statusCode, UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(result.continuationPoint.length, 0);
    UA_ExpandedNodeId wanted = expanded(target);
    size_t matches = 0;
    for(size_t i = 0; i < result.referencesSize; ++i) {
        if(UA_ExpandedNodeId_equal(&result.references[i].nodeId, &wanted))
            ++matches;
    }
    UA_BrowseResult_clear(&result);
    ck_assert_uint_le(matches, 1);
    return matches != 0;
}

static void
checkEventReference(UA_NodeId source, UA_NodeId refType, UA_NodeId target,
                    UA_Boolean forward, UA_Boolean allowed) {
    ck_assert(!hasEventReference(source, refType, target, UA_BROWSEDIRECTION_FORWARD));
    ck_assert(!hasEventReference(target, refType, source, UA_BROWSEDIRECTION_INVERSE));
    UA_StatusCode status = forward ? linkNodes(source, refType, target, true) :
                                    linkNodes(target, refType, source, false);
    ck_assert_uint_eq(status, allowed ? UA_STATUSCODE_GOOD :
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert(hasEventReference(source, refType, target, UA_BROWSEDIRECTION_FORWARD) == allowed);
    ck_assert(hasEventReference(target, refType, source, UA_BROWSEDIRECTION_INVERSE) == allowed);
    if(allowed)
        ck_assert_uint_eq(UA_Server_deleteReference(server, source, refType, true,
                                                    expanded(target), true),
                          UA_STATUSCODE_GOOD);
}

static UA_NodeId
addFixtureMethod(UA_UInt32 id, UA_NodeId parent) {
    UA_NodeId method = UA_NODEID_NUMERIC(1, id);
    ck_assert_uint_eq(UA_Server_addMethodNode(
        server, method, parent, UA_NS0ID(HASCOMPONENT), UA_QUALIFIEDNAME(1, "Method"),
        UA_MethodAttributes_default, NULL, 0, NULL, 0, NULL, NULL, NULL),
        UA_STATUSCODE_GOOD);
    return method;
}

START_TEST(EventReferenceEndpoints) {
    UA_Boolean always = (_i & 2) != 0;
    UA_Boolean forward = (_i & 1) == 0;
    UA_NodeId refType = always ? UA_NS0ID(ALWAYSGENERATESEVENT) : UA_NS0ID(GENERATESEVENT);
    UA_NodeId baseEvent = UA_NS0ID(BASEEVENTTYPE);
    UA_NodeId owner = addObjectType(60001, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_NodeId event = addObjectType(60002, baseEvent, false);
    UA_NodeId ordinary = addObject(60003, UA_NS0ID(OBJECTSFOLDER), UA_NS0ID(ORGANIZES), owner);
    UA_NodeId method = addFixtureMethod(60004, owner);
    UA_NodeId variableType = UA_NODEID_NUMERIC(1, 60005);
    UA_VariableTypeAttributes attr = UA_VariableTypeAttributes_default;
    attr.dataType = UA_NS0ID(INT32);
    attr.valueRank = UA_VALUERANK_SCALAR;
    UA_Int32 value = 0;
    UA_Variant_setScalar(&attr.value, &value, &UA_TYPES[UA_TYPES_INT32]);
    ck_assert_uint_eq(UA_Server_addVariableTypeNode(
        server, variableType, UA_NS0ID(BASEDATAVARIABLETYPE), UA_NS0ID(HASSUBTYPE),
        UA_QUALIFIEDNAME(1, "VariableType"), UA_NODEID_NULL, attr, NULL, NULL),
        UA_STATUSCODE_GOOD);

    checkEventReference(owner, refType, baseEvent, forward, !always);
    checkEventReference(variableType, refType, baseEvent, forward, !always);
    checkEventReference(ordinary, refType, baseEvent, forward, false);

    /* Native model authoring remains unchecked, but a non-rule Object
     * does not qualify the Method as an InstanceDeclaration. */
    UA_NodeId hasRule = UA_NS0ID(HASMODELLINGRULE);
    ck_assert_uint_eq(UA_Server_addReference(server, method, hasRule, expanded(ordinary), true),
                      UA_STATUSCODE_GOOD);
    checkEventReference(method, refType, baseEvent, forward, false);
    ck_assert_uint_eq(UA_Server_deleteReference(server, method, hasRule, true,
                                               expanded(ordinary), true), UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(method, hasRule, UA_NS0ID(MODELLINGRULE_OPTIONAL), true),
                      UA_STATUSCODE_GOOD);
    checkEventReference(method, refType, baseEvent, forward, true);
    checkEventReference(method, refType, event, forward, true);
    checkEventReference(method, refType, owner, forward, false);
    checkEventReference(method, refType, ordinary, forward, false);
} END_TEST

START_TEST(EventMethodOwnership) {
    UA_Boolean forward = (_i & 1) == 0;
    UA_NodeId refType = (_i & 2) ? UA_NS0ID(ALWAYSGENERATESEVENT) : UA_NS0ID(GENERATESEVENT);
    UA_NodeId owner = addObjectType(60001, UA_NS0ID(BASEOBJECTTYPE), false);
    UA_NodeId component = addObject(60002, owner, UA_NS0ID(HASCOMPONENT), UA_NS0ID(BASEOBJECTTYPE));
    UA_NodeId method = addFixtureMethod(60003, component);
    UA_NodeId baseEvent = UA_NS0ID(BASEEVENTTYPE);
    UA_NodeId hasRule = UA_NS0ID(HASMODELLINGRULE);
    UA_NodeId mandatory = UA_NS0ID(MODELLINGRULE_MANDATORY);
    checkEventReference(method, refType, baseEvent, forward, false);
    ck_assert_uint_eq(linkNodes(method, hasRule, mandatory, true), UA_STATUSCODE_GOOD);
    checkEventReference(method, refType, baseEvent, forward, false);
    ck_assert_uint_eq(linkNodes(component, hasRule, mandatory, true), UA_STATUSCODE_GOOD);
    checkEventReference(method, refType, baseEvent, forward, true);

    /* Two paths to the same owner are not two owners. */
    ck_assert_uint_eq(linkNodes(owner, UA_NS0ID(HASCOMPONENT), method, true), UA_STATUSCODE_GOOD);
    checkEventReference(method, refType, baseEvent, forward, true);
    UA_NodeId second = addObjectType(60004, owner, false);
    ck_assert_uint_eq(linkNodes(second, UA_NS0ID(HASCOMPONENT), method, true), UA_STATUSCODE_GOOD);
    checkEventReference(method, refType, baseEvent, forward, false);
} END_TEST

static UA_NodeId
addNotifier(UA_UInt32 id) {
    UA_NodeId node = UA_NODEID_NUMERIC(1, id);
    UA_ObjectAttributes attr = UA_ObjectAttributes_default;
    attr.eventNotifier = UA_EVENTNOTIFIER_SUBSCRIBE_TO_EVENT;
    ck_assert_uint_eq(UA_Server_addObjectNode(
        server, node, UA_NS0ID(OBJECTSFOLDER), UA_NS0ID(ORGANIZES),
        UA_QUALIFIEDNAME(1, "Notifier"), UA_NS0ID(BASEOBJECTTYPE), attr, NULL, NULL),
        UA_STATUSCODE_GOOD);
    return node;
}

START_TEST(NotifierTargets) {
    UA_NodeId source = addNotifier(60001);
    UA_NodeId forwardTarget = addNotifier(60002);
    UA_NodeId inverseTarget = addNotifier(60003);
    UA_NodeId ordinary = addObject(60004, UA_NS0ID(OBJECTSFOLDER),
                                   UA_NS0ID(ORGANIZES), UA_NS0ID(BASEOBJECTTYPE));
    UA_NodeId hasNotifier = UA_NS0ID(HASNOTIFIER);
    ck_assert_uint_eq(linkNodes(source, hasNotifier, forwardTarget, true),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(inverseTarget, hasNotifier, source, false),
                      UA_STATUSCODE_GOOD);
    ck_assert_uint_eq(linkNodes(source, hasNotifier, UA_NS0ID(BASEOBJECTTYPE), true),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);
    ck_assert_uint_eq(linkNodes(ordinary, hasNotifier, source, false),
                      UA_STATUSCODE_BADREFERENCENOTALLOWED);

    /* The native API retains its existing behavior for model loading. */
    ck_assert_uint_eq(UA_Server_addReference(server, source, hasNotifier,
                                            expanded(ordinary), true),
                      UA_STATUSCODE_GOOD);
} END_TEST

#endif

int main(void) {
    Suite *suite = suite_create("Reference model constraints");
    TCase *tc = tcase_create("Address space");
    tcase_add_checked_fixture(tc, setup, teardown);
    tcase_add_test(tc, ReferenceCardinality);
    tcase_add_test(tc, OrganizesAndEncoding);
    tcase_add_test(tc, EncodingHasOneOwner);
#ifdef UA_GENERATED_NAMESPACE_ZERO_FULL
    tcase_add_test(tc, PreserveLegacyNamespaceZeroEncoding);
#endif
    tcase_add_test(tc, ModellingRuleAndInterface);
    tcase_add_test(tc, AddInEndpoints);
#ifdef UA_ENABLE_SUBSCRIPTIONS_EVENTS
    tcase_add_test(tc, NotifierTargets);
    tcase_add_loop_test(tc, EventReferenceEndpoints, 0, 4);
    tcase_add_loop_test(tc, EventMethodOwnership, 0, 4);
#endif
    suite_add_tcase(suite, tc);
    SRunner *runner = srunner_create(suite);
    srunner_run_all(runner, CK_NORMAL);
    int failed = srunner_ntests_failed(runner);
    srunner_free(runner);
    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
