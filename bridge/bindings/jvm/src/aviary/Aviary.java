package aviary;

import java.lang.foreign.*;
import java.nio.charset.StandardCharsets;
import static java.lang.foreign.ValueLayout.*;

/**
 * Aviary JVM binding (Java FFM / Panama). Drives the full node - create a
 * chain, accounts, transfer, produce blocks, stream events, metrics, light-client
 * verification - plus EVM/Bitcoin/Solana interop, over the C ABI. Usable from
 * Java and Kotlin alike.
 */
public final class Aviary implements AutoCloseable {
    private final Linker linker = Linker.nativeLinker();
    private final SymbolLookup lib;
    private final NativeFunction.Releases releases;

    static final MemoryLayout RES = NativeFunction.RESULT;

    private final NativeFunction init, version, backend, nodeNew, nodeFree, newAccount, addr, credit,
            submit, submitFee, produce, height, balance, nonce, mempool, stateRoot, drain, metrics, prove,
            verifyProof, ethAddr, btcAddr, solAddr,
            newAccountHybrid, submitHybrid,
            ksNew, ksAdd, ksReveal, ksSerialise, ksLoad, ksUnlock, ksUnlocked, ksFree,
            kemKeygen, pSealPass, pOpenPass, pSealTo, pOpenTo, pSealSigned, pOpenSigned,
            thCreate, thInfo, thSeal, thUnseal, thCommit, thCerNew, thCerFree, thSign, thVerify, thAgg,
            asDescribe, txEncode, smSeal, smNew, smAdd, smSize, smReveal, smFree,
            bbsKeygen, credPolicyEncode, credPolicyHash, credIssue, credPresent,
            credGateNew, credGateRevoke, credGateAdmit, credGateFree,
            credPolicyEncodeEx, membershipCommit, blindIssue, finalizeMembership,
            credPresentPseud, credGateAdmitPseud, credGateRevokeNym, credGateNoteAdmission,
            blsKeygen, bpEncode, bpHash, registryIds, genesisBuild, genesisCommitBp, genesisHash,
            chainAssemble, chainHeight, chainBlueprint, chainPropose, chainSeal, chainMine, chainSubmit, chainFree, chainDrainEvents, chainSetEventHook, chainMetrics,
            regAddEngine, regAddProposer,
            genesisHeaderH, childRegEncode, subchainPolicyEncode, genesisCommitSubchains, genesisCommitBinding,
            blockHeaderH, headerSubchainRootH, certifiedHeaderEncode, anchorEncode, chainProposeAnchored, chainCertify,
            chainChildTip, chainSubchainHop, chainProveAccount, subchainProofEncode, subchainProofVerify,
            chainChainId, chainStateRoot, chainAddTx, chainPendingCount, chainRecord, chainRecordNonce, chainProveRecord, recordTxSign, recordFromProofH, addressOfH,
            ksSignRecord, recordTxSignHybrid, peerRecordSign, peerRecordVerify, peerRecordFields, bookNew, bookDecode, bookEncode, bookAdd, bookMerge, bookGet, bookContains, bookSize, bookRecords, bookFree,
            noiseIdentity, noiseInitiate, noiseAccept, noiseMessage, noiseCompleteInit, noiseCompleteResp, noiseProof, noiseVerifyProof, noiseOpen, noisePeerIdentity, noisePeerStatic, noiseHash, noiseEncrypt, noiseDecrypt, noiseFree, admChallenge, admAnswer, admGranted,
            chainScheduleValidators, chainValidatorsH,
            lcNew, lcAccept, lcAcceptSkipping, lcHeight, lcTip, lcValidators, lcSetTrust, lcSetMaxSkip, lcFree,
            treeNodeEncode, treeSpecError, treeBuild, treeChainIds, treeHeight, treeGenesis, treeTip, treePending, treeProduce,
            treeProve, treeVerify, treeSetTxSource, treeSetFinalized, treeFree;
    private final NativeFunction nodeSetEventHook, nodeSnapshot, nodeRestore, nodeRestoreReplay, nodeNextNonce, nodeBlockAt, nodeSubmitTx, nodeSubmitKs,
            ksSign, ksPublicKey, ksHas, ksAddresses, ksLock,
            netNew, netAddPeer, netSetTxs, netStart, netOnGossip, netOnTimeout, netAdvance, netCommitted, netHeight,
            netPeerBanned, netReplayLog, netTip, netStateRoot, netBalance, netProve, netRecordH, netRecordNonceH, netProveRecordH, netFree, netDrainEvents, netSetEventHook, netMetrics,
            secIdentity, secInitiate, secAccept, secHandshake, secComplete, secOpen, secPeer, secEncrypt, secDecrypt, secFree;
    private final NativeFunction hashH, encodedHeaderHashH, registrarEncode, dynPolicyEncode,
            opRegisterH, opCloseH, opSetRegistrarsH, opDigestH, opSignH, opAddApprovalH,
            chainProposeSubchain, chainRegistryCounts, chainChildRecord, chainChildProof, childProofVerify,
            chainPendingAnchor, chainSubchainHopV2, subchainProofV2Encode, subchainProofV2Verify,
            chainTipH, chainSnapshotH, chainRestoreH, chainSnapshotErrorH,
            chainArchiveEnable, chainArchiveRange, chainArchivedBlock, chainArchivedCert, chainArchivePrune,
            treeSnapshot, treeRestore;

    public Aviary() {
        lib = SymbolLookup.libraryLookup(NativeLoader.resolve(), Arena.global());
        releases   = NativeFunction.Releases.of(linker, lib);
        init       = h("aviary_init", FunctionDescriptor.of(JAVA_INT));
        version    = h("aviary_version", FunctionDescriptor.of(ADDRESS));
        backend    = h("aviary_crypto_backend_version", FunctionDescriptor.of(ADDRESS));
        nodeNew    = h("aviary_node_new", FunctionDescriptor.of(ADDRESS, JAVA_LONG));
        nodeFree   = h("aviary_node_free", FunctionDescriptor.ofVoid(ADDRESS));
        newAccount = h("aviary_node_new_account", FunctionDescriptor.of(RES, ADDRESS));
        addr       = h("aviary_account_address", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        credit     = h("aviary_node_credit", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        submit     = h("aviary_node_submit_transfer", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        submitFee  = h("aviary_node_submit_transfer_fee", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG, JAVA_LONG));
        newAccountHybrid = h("aviary_node_new_account_hybrid", FunctionDescriptor.of(RES, ADDRESS));
        submitHybrid = h("aviary_node_submit_transfer_hybrid", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        produce    = h("aviary_node_produce_block", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS));
        height     = h("aviary_node_height", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        balance    = h("aviary_node_balance", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS));
        nonce      = h("aviary_node_nonce", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS));
        mempool    = h("aviary_node_mempool_size", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        stateRoot  = h("aviary_node_state_root", FunctionDescriptor.of(RES, ADDRESS));
        drain      = h("aviary_node_drain_events", FunctionDescriptor.of(RES, ADDRESS));
        metrics    = h("aviary_node_metrics", FunctionDescriptor.of(RES, ADDRESS));
        prove      = h("aviary_node_prove_account", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        verifyProof= h("aviary_verify_state_proof", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        ethAddr    = h("aviary_eth_address", FunctionDescriptor.of(RES, ADDRESS));
        btcAddr    = h("aviary_btc_address", FunctionDescriptor.of(RES, ADDRESS));
        solAddr    = h("aviary_sol_address", FunctionDescriptor.of(RES, ADDRESS));
        ksNew      = h("aviary_keystore_new", FunctionDescriptor.of(ADDRESS, ADDRESS));
        ksAdd      = h("aviary_keystore_add_account", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS));
        ksReveal   = h("aviary_keystore_reveal", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        ksSerialise= h("aviary_keystore_serialise", FunctionDescriptor.of(RES, ADDRESS));
        ksLoad     = h("aviary_keystore_load", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG));
        ksUnlock   = h("aviary_keystore_unlock", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS));
        ksUnlocked = h("aviary_keystore_unlocked", FunctionDescriptor.of(JAVA_INT, ADDRESS));
        ksFree     = h("aviary_keystore_free", FunctionDescriptor.ofVoid(ADDRESS));
        kemKeygen  = h("aviary_hybrid_kem_keygen", FunctionDescriptor.of(RES));
        pSealPass  = h("aviary_portable_seal_passphrase", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        pOpenPass  = h("aviary_portable_open_passphrase", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS));
        pSealTo    = h("aviary_portable_seal_to", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        pOpenTo    = h("aviary_portable_open_to", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        pSealSigned= h("aviary_portable_seal_signed_to", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        pOpenSigned= h("aviary_portable_open_signed_from", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        thCreate   = h("aviary_threshold_create", FunctionDescriptor.of(RES, JAVA_SHORT, JAVA_SHORT));
        thInfo     = h("aviary_threshold_share_info", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        thSeal     = h("aviary_threshold_share_seal", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        thUnseal   = h("aviary_threshold_share_unseal", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS));
        thCommit   = h("aviary_threshold_commit", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        thCerNew   = h("aviary_threshold_ceremony_new", FunctionDescriptor.of(ADDRESS, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        thCerFree  = h("aviary_threshold_ceremony_free", FunctionDescriptor.ofVoid(ADDRESS));
        thSign     = h("aviary_threshold_sign", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS));
        thVerify   = h("aviary_threshold_verify_share", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_SHORT, ADDRESS, ADDRESS));
        thAgg      = h("aviary_threshold_aggregate", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, ADDRESS, JAVA_LONG));
        asDescribe = h("aviary_assurance_describe", FunctionDescriptor.of(RES, JAVA_SHORT));
        txEncode   = h("aviary_tx_encode", FunctionDescriptor.of(RES, JAVA_BYTE, JAVA_LONG, JAVA_BYTE, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        smSeal     = h("aviary_sealed_tx_seal", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        smNew      = h("aviary_sealed_mempool_new", FunctionDescriptor.of(ADDRESS, JAVA_LONG));
        smAdd      = h("aviary_sealed_mempool_add", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        smSize     = h("aviary_sealed_mempool_size", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        smReveal   = h("aviary_sealed_mempool_reveal", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG, JAVA_LONG));
        smFree     = h("aviary_sealed_mempool_free", FunctionDescriptor.ofVoid(ADDRESS));
        bbsKeygen  = h("aviary_bbs_keygen", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        credPolicyEncode = h("aviary_credential_policy_encode", FunctionDescriptor.of(RES, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_INT, JAVA_BYTE));
        credPolicyHash = h("aviary_credential_policy_hash", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        credIssue  = h("aviary_credential_issue", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_BYTE, JAVA_LONG, JAVA_INT));
        credPresent = h("aviary_credential_present", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        credGateNew = h("aviary_credential_gate_new", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG));
        credGateRevoke = h("aviary_credential_gate_revoke_epoch", FunctionDescriptor.ofVoid(ADDRESS, JAVA_INT));
        credGateAdmit = h("aviary_credential_gate_admit", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        credGateFree = h("aviary_credential_gate_free", FunctionDescriptor.ofVoid(ADDRESS));
        credPolicyEncodeEx = h("aviary_credential_policy_encode_ex", FunctionDescriptor.of(RES, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_INT, JAVA_BYTE, JAVA_BYTE));
        membershipCommit = h("aviary_membership_commit", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        blindIssue = h("aviary_blind_issue", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_BYTE, JAVA_LONG, JAVA_INT));
        finalizeMembership = h("aviary_finalize_membership", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        credPresentPseud = h("aviary_credential_present_pseudonymous", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        credGateAdmitPseud = h("aviary_credential_gate_admit_pseudonymous", FunctionDescriptor.of(RES, ADDRESS, JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        credGateRevokeNym = h("aviary_credential_gate_revoke_nym", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, JAVA_LONG));
        credGateNoteAdmission = h("aviary_credential_gate_note_admission", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        blsKeygen  = h("aviary_bls_keygen", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        bpEncode   = h("aviary_blueprint_encode", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, ADDRESS, ADDRESS, JAVA_LONG));
        bpHash     = h("aviary_blueprint_hash", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        registryIds = h("aviary_registry_ids", FunctionDescriptor.of(RES, JAVA_BYTE));
        genesisBuild = h("aviary_genesis_build", FunctionDescriptor.of(RES, JAVA_LONG, JAVA_LONG, JAVA_SHORT, JAVA_BYTE, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS, JAVA_LONG));
        genesisCommitBp = h("aviary_genesis_commit_blueprint", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        genesisHash = h("aviary_genesis_hash", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainAssemble = h("aviary_chain_assemble", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainHeight = h("aviary_chain_height", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        chainBlueprint = h("aviary_chain_blueprint", FunctionDescriptor.of(RES, ADDRESS));
        chainPropose = h("aviary_chain_propose", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainSeal  = h("aviary_chain_seal", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        chainMine  = h("aviary_chain_mine", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        chainSubmit = h("aviary_chain_submit", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainFree  = h("aviary_chain_free", FunctionDescriptor.ofVoid(ADDRESS));
        chainDrainEvents = h("aviary_chain_drain_events", FunctionDescriptor.of(RES, ADDRESS));
        chainSetEventHook = h("aviary_chain_set_event_hook", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, ADDRESS));
        chainMetrics = h("aviary_chain_metrics", FunctionDescriptor.of(RES, ADDRESS));
        chainChainId = h("aviary_chain_chain_id", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        ksSignRecord = h("aviary_keystore_sign_record", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_BYTE, ADDRESS, JAVA_LONG));
        recordTxSignHybrid = h("aviary_record_tx_sign_hybrid", FunctionDescriptor.of(RES, JAVA_LONG, JAVA_LONG, ADDRESS, JAVA_BYTE, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        peerRecordSign = h("aviary_peer_record_sign", FunctionDescriptor.of(RES, JAVA_INT, ADDRESS, JAVA_SHORT, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        peerRecordVerify = h("aviary_peer_record_verify", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG));
        peerRecordFields = h("aviary_peer_record_fields", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        bookNew = h("aviary_address_book_new", FunctionDescriptor.of(ADDRESS));
        bookDecode = h("aviary_address_book_decode", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG));
        bookEncode = h("aviary_address_book_encode", FunctionDescriptor.of(RES, ADDRESS));
        bookAdd = h("aviary_address_book_add", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        bookMerge = h("aviary_address_book_merge", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS, JAVA_LONG));
        bookGet = h("aviary_address_book_get", FunctionDescriptor.of(RES, ADDRESS, JAVA_INT));
        bookContains = h("aviary_address_book_contains", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_INT));
        bookSize = h("aviary_address_book_size", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        bookRecords = h("aviary_address_book_records", FunctionDescriptor.of(RES, ADDRESS));
        bookFree = h("aviary_address_book_free", FunctionDescriptor.ofVoid(ADDRESS));
        noiseIdentity = h("aviary_noise_identity_generate", FunctionDescriptor.of(RES));
        noiseInitiate = h("aviary_noise_initiate", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        noiseAccept = h("aviary_noise_accept", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        noiseMessage = h("aviary_noise_handshake_message", FunctionDescriptor.of(RES, ADDRESS));
        noiseCompleteInit = h("aviary_noise_complete_initiator", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        noiseCompleteResp = h("aviary_noise_complete_responder", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        noiseProof = h("aviary_noise_identity_proof", FunctionDescriptor.of(RES, ADDRESS));
        noiseVerifyProof = h("aviary_noise_verify_identity_proof", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        noiseOpen = h("aviary_noise_open", FunctionDescriptor.of(JAVA_INT, ADDRESS));
        noisePeerIdentity = h("aviary_noise_peer_identity", FunctionDescriptor.of(RES, ADDRESS));
        noisePeerStatic = h("aviary_noise_peer_static", FunctionDescriptor.of(RES, ADDRESS));
        noiseHash = h("aviary_noise_handshake_hash", FunctionDescriptor.of(RES, ADDRESS));
        noiseEncrypt = h("aviary_noise_encrypt", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        noiseDecrypt = h("aviary_noise_decrypt", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        noiseFree = h("aviary_noise_free", FunctionDescriptor.ofVoid(ADDRESS));
        admChallenge = h("aviary_admission_challenge", FunctionDescriptor.of(RES, JAVA_INT));
        admAnswer = h("aviary_admission_answer", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        admGranted = h("aviary_admission_granted", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        chainStateRoot = h("aviary_chain_state_root", FunctionDescriptor.of(RES, ADDRESS));
        chainAddTx = h("aviary_chain_add_tx", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        chainPendingCount = h("aviary_chain_pending_count", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        chainRecord = h("aviary_chain_record", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        chainRecordNonce = h("aviary_chain_record_nonce", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS));
        chainProveRecord = h("aviary_chain_prove_record", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        recordTxSign = h("aviary_record_tx_sign", FunctionDescriptor.of(RES, JAVA_LONG, JAVA_LONG, ADDRESS, JAVA_BYTE, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        recordFromProofH = h("aviary_record_from_proof", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        addressOfH = h("aviary_address_of", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        regAddEngine = h("aviary_registry_add_engine", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, ADDRESS, ADDRESS, JAVA_INT));
        regAddProposer = h("aviary_registry_add_proposer", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, ADDRESS));
        genesisHeaderH = h("aviary_genesis_header", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        childRegEncode = h("aviary_child_registration_encode", FunctionDescriptor.of(RES, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS, JAVA_LONG, JAVA_BYTE));
        subchainPolicyEncode = h("aviary_subchain_policy_encode", FunctionDescriptor.of(RES, JAVA_SHORT, JAVA_BYTE, JAVA_SHORT, JAVA_SHORT, ADDRESS, JAVA_LONG));
        genesisCommitSubchains = h("aviary_genesis_commit_subchain_policy", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        genesisCommitBinding = h("aviary_genesis_commit_parent_binding", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS));
        blockHeaderH = h("aviary_block_header", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        headerSubchainRootH = h("aviary_header_subchain_root", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        certifiedHeaderEncode = h("aviary_certified_header_encode", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        anchorEncode = h("aviary_anchor_encode", FunctionDescriptor.of(RES, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainProposeAnchored = h("aviary_chain_propose_anchored", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainCertify = h("aviary_chain_certify", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        chainChildTip = h("aviary_chain_child_tip", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainSubchainHop = h("aviary_chain_subchain_hop", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainProveAccount = h("aviary_chain_prove_account", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        subchainProofEncode = h("aviary_subchain_proof_encode", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        subchainProofVerify = h("aviary_subchain_proof_verify", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        chainScheduleValidators = h("aviary_chain_schedule_validators", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, ADDRESS, JAVA_LONG));
        chainValidatorsH = h("aviary_chain_validators", FunctionDescriptor.of(RES, ADDRESS));
        lcNew = h("aviary_light_client_new", FunctionDescriptor.of(ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        lcAccept = h("aviary_light_client_accept", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        lcAcceptSkipping = h("aviary_light_client_accept_skipping", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        lcHeight = h("aviary_light_client_height", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        lcTip = h("aviary_light_client_tip", FunctionDescriptor.of(RES, ADDRESS));
        lcValidators = h("aviary_light_client_validators", FunctionDescriptor.of(RES, ADDRESS));
        lcSetTrust = h("aviary_light_client_set_trust_level", FunctionDescriptor.ofVoid(ADDRESS, JAVA_INT, JAVA_INT));
        lcSetMaxSkip = h("aviary_light_client_set_max_skip", FunctionDescriptor.ofVoid(ADDRESS, JAVA_LONG));
        lcFree = h("aviary_light_client_free", FunctionDescriptor.ofVoid(ADDRESS));
        treeNodeEncode = h("aviary_chain_tree_node_encode", FunctionDescriptor.of(RES, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_SHORT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS, ADDRESS, JAVA_LONG, JAVA_SHORT, JAVA_SHORT, ADDRESS, JAVA_LONG));
        treeSpecError = h("aviary_chain_tree_spec_error", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        treeBuild = h("aviary_chain_tree_build", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG));
        treeChainIds = h("aviary_chain_tree_chain_ids", FunctionDescriptor.of(RES, ADDRESS));
        treeHeight = h("aviary_chain_tree_height", FunctionDescriptor.of(JAVA_LONG, ADDRESS, JAVA_LONG));
        treeGenesis = h("aviary_chain_tree_genesis", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        treeTip = h("aviary_chain_tree_tip", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        treePending = h("aviary_chain_tree_pending_anchors", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG));
        treeProduce = h("aviary_chain_tree_produce", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, JAVA_LONG));
        treeProve = h("aviary_chain_tree_prove_account", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS));
        treeVerify = h("aviary_chain_tree_verify", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        treeSetTxSource = h("aviary_chain_tree_set_tx_source", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, ADDRESS));
        treeSetFinalized = h("aviary_chain_tree_set_finalized_hook", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, ADDRESS));
        treeFree = h("aviary_chain_tree_free", FunctionDescriptor.ofVoid(ADDRESS));
        nodeSetEventHook = h("aviary_node_set_event_hook", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, ADDRESS));
        nodeSnapshot = h("aviary_node_snapshot", FunctionDescriptor.of(RES, ADDRESS));
        nodeRestore = h("aviary_node_restore", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG));
        nodeRestoreReplay = h("aviary_node_restore_replay", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG));
        nodeNextNonce = h("aviary_node_next_nonce", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS));
        nodeBlockAt = h("aviary_node_block_at", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        nodeSubmitTx = h("aviary_node_submit_tx", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        nodeSubmitKs = h("aviary_node_submit_transfer_keystore", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, ADDRESS, ADDRESS, JAVA_LONG, JAVA_LONG, JAVA_LONG));
        ksSign = h("aviary_keystore_sign_transfer", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, ADDRESS, JAVA_LONG, JAVA_LONG, JAVA_LONG));
        ksPublicKey = h("aviary_keystore_public_key", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        ksHas = h("aviary_keystore_has", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS));
        ksAddresses = h("aviary_keystore_addresses", FunctionDescriptor.of(RES, ADDRESS));
        ksLock = h("aviary_keystore_lock", FunctionDescriptor.ofVoid(ADDRESS));
        netNew = h("aviary_net_node_new", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, JAVA_LONG));
        netAddPeer = h("aviary_net_node_add_peer", FunctionDescriptor.ofVoid(ADDRESS, JAVA_INT));
        netSetTxs = h("aviary_net_node_set_transactions", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        netStart = h("aviary_net_node_start", FunctionDescriptor.of(RES, ADDRESS));
        netOnGossip = h("aviary_net_node_on_gossip", FunctionDescriptor.of(RES, ADDRESS, JAVA_INT, ADDRESS, JAVA_LONG));
        netOnTimeout = h("aviary_net_node_on_timeout", FunctionDescriptor.of(RES, ADDRESS, JAVA_BYTE, JAVA_INT));
        netAdvance = h("aviary_net_node_advance", FunctionDescriptor.of(RES, ADDRESS));
        netCommitted = h("aviary_net_node_committed", FunctionDescriptor.of(JAVA_INT, ADDRESS));
        netHeight = h("aviary_net_node_height", FunctionDescriptor.of(JAVA_LONG, ADDRESS));
        netPeerBanned = h("aviary_net_node_peer_banned", FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_INT));
        netReplayLog = h("aviary_net_node_replay_log", FunctionDescriptor.of(RES, ADDRESS));
        netTip = h("aviary_net_node_tip", FunctionDescriptor.of(RES, ADDRESS));
        netStateRoot = h("aviary_net_node_state_root", FunctionDescriptor.of(RES, ADDRESS));
        netBalance = h("aviary_net_node_balance", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS));
        netProve = h("aviary_net_node_prove_account", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        netRecordH = h("aviary_net_node_record", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        netRecordNonceH = h("aviary_net_node_record_nonce", FunctionDescriptor.of(JAVA_LONG, ADDRESS, ADDRESS));
        netProveRecordH = h("aviary_net_node_prove_record", FunctionDescriptor.of(RES, ADDRESS, ADDRESS));
        netFree = h("aviary_net_node_free", FunctionDescriptor.ofVoid(ADDRESS));
        netDrainEvents = h("aviary_net_node_drain_events", FunctionDescriptor.of(RES, ADDRESS));
        netSetEventHook = h("aviary_net_node_set_event_hook", FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, ADDRESS));
        netMetrics = h("aviary_net_node_metrics", FunctionDescriptor.of(RES, ADDRESS));
        secIdentity = h("aviary_secure_identity_generate", FunctionDescriptor.of(RES));
        secInitiate = h("aviary_secure_initiate", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        secAccept = h("aviary_secure_accept", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        secHandshake = h("aviary_secure_handshake_message", FunctionDescriptor.of(RES, ADDRESS));
        secComplete = h("aviary_secure_complete", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        secOpen = h("aviary_secure_open", FunctionDescriptor.of(JAVA_INT, ADDRESS));
        secPeer = h("aviary_secure_peer_identity", FunctionDescriptor.of(RES, ADDRESS));
        secEncrypt = h("aviary_secure_encrypt", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        secDecrypt = h("aviary_secure_decrypt", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        secFree = h("aviary_secure_free", FunctionDescriptor.ofVoid(ADDRESS));
        hashH = h("aviary_hash", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        encodedHeaderHashH = h("aviary_encoded_header_hash", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        registrarEncode = h("aviary_registrar_encode", FunctionDescriptor.of(RES, JAVA_BYTE, ADDRESS, JAVA_LONG));
        dynPolicyEncode = h("aviary_dynamic_subchain_policy_encode", FunctionDescriptor.of(RES, JAVA_BYTE, JAVA_INT, JAVA_SHORT, JAVA_SHORT, JAVA_SHORT, JAVA_BYTE, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        opRegisterH = h("aviary_subchain_op_register", FunctionDescriptor.of(RES, JAVA_INT, JAVA_LONG, ADDRESS, JAVA_LONG));
        opCloseH = h("aviary_subchain_op_close", FunctionDescriptor.of(RES, JAVA_INT, JAVA_LONG, JAVA_LONG, JAVA_LONG, ADDRESS));
        opSetRegistrarsH = h("aviary_subchain_op_set_registrars", FunctionDescriptor.of(RES, JAVA_INT, JAVA_LONG, JAVA_BYTE, ADDRESS, JAVA_LONG));
        opDigestH = h("aviary_subchain_op_digest", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS));
        opSignH = h("aviary_subchain_op_sign", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS, JAVA_SHORT, JAVA_BYTE, ADDRESS, JAVA_LONG));
        opAddApprovalH = h("aviary_subchain_op_add_approval", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, JAVA_SHORT, ADDRESS, JAVA_LONG));
        chainProposeSubchain = h("aviary_chain_propose_subchain", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainRegistryCounts = h("aviary_chain_registry_counts", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, ADDRESS, ADDRESS));
        chainChildRecord = h("aviary_chain_child_record", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainChildProof = h("aviary_chain_child_proof", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        childProofVerify = h("aviary_child_proof_verify", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_LONG));
        chainPendingAnchor = h("aviary_chain_pending_anchor", FunctionDescriptor.of(RES, ADDRESS, ADDRESS, JAVA_SHORT));
        chainSubchainHopV2 = h("aviary_chain_subchain_hop_v2", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        subchainProofV2Encode = h("aviary_subchain_proof_v2_encode", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        subchainProofV2Verify = h("aviary_subchain_proof_v2_verify", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG));
        chainTipH = h("aviary_chain_tip", FunctionDescriptor.of(RES, ADDRESS));
        chainSnapshotH = h("aviary_chain_snapshot", FunctionDescriptor.of(RES, ADDRESS));
        chainRestoreH = h("aviary_chain_restore", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, JAVA_INT, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainSnapshotErrorH = h("aviary_chain_snapshot_error", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        chainArchiveEnable = h("aviary_chain_archive_enable", FunctionDescriptor.of(JAVA_INT, ADDRESS));
        chainArchiveRange = h("aviary_chain_archive_range", FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, ADDRESS));
        chainArchivedBlock = h("aviary_chain_archived_block", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainArchivedCert = h("aviary_chain_archived_certificate", FunctionDescriptor.of(RES, ADDRESS, JAVA_LONG));
        chainArchivePrune = h("aviary_chain_archive_prune", FunctionDescriptor.of(JAVA_LONG, ADDRESS, JAVA_LONG));
        treeSnapshot = h("aviary_chain_tree_snapshot", FunctionDescriptor.of(RES, ADDRESS));
        treeRestore = h("aviary_chain_tree_restore", FunctionDescriptor.of(ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        try { if ((int) init.invoke() != 0) throw new IllegalStateException("init failed"); }
        catch (Throwable t) { throw failure(t); }
    }

    public record Account(byte[] secret, byte[] publicKey, byte[] address) {}

    public String version()        { return cstr(invokePtr(version)); }
    public String cryptoBackend()  { return cstr(invokePtr(backend)); }

    public String ethAddress(byte[] secret32) { return new String(call1(ethAddr, secret32), StandardCharsets.UTF_8); }
    public String btcAddress(byte[] secret32) { return new String(call1(btcAddr, secret32), StandardCharsets.UTF_8); }
    public String solAddress(byte[] edSecret) { return new String(call1(solAddr, edSecret), StandardCharsets.UTF_8); }

    // -- Portable account export (tiered encrypted backup) ----------------------

    /** A signing account's material (or a KEM device key), returned by the open calls. */
    public record PortableAccount(byte[] publicKey, byte[] secret) {}
    public record ValidatorEntry(byte[] publicKey, long power) {}

    private PortableAccount splitBlob(byte[] blob) {
        int pl = ((blob[0] & 0xFF) << 24) | ((blob[1] & 0xFF) << 16) | ((blob[2] & 0xFF) << 8) | (blob[3] & 0xFF);
        return new PortableAccount(java.util.Arrays.copyOfRange(blob, 4, 4 + pl),
                                   java.util.Arrays.copyOfRange(blob, 4 + pl, blob.length));
    }

    /** A hybrid-KEM device keypair for the recipient-bound export tiers. */
    public PortableAccount hybridKemKeypair() {
        try { return splitBlob((byte[]) kemKeygen.invoke()); }
        catch (Throwable t) { throw failure(t); }
    }

    /** Tier 1 - seal an account under a passphrase (ops=mem=0 -> SENSITIVE preset). */
    public byte[] sealAccountPassphrase(byte[] pub, byte[] secret, String passphrase, long ops, long mem) {
        try { return (byte[]) pSealPass.invoke(pub, (long) pub.length,
                secret, (long) secret.length, passphrase, ops, mem); }
        catch (Throwable t) { throw failure(t); }
    }
    public PortableAccount openAccountPassphrase(byte[] envelope, String passphrase) {
        try { return splitBlob((byte[]) pOpenPass.invoke(envelope, (long) envelope.length, passphrase)); }
        catch (Throwable t) { throw failure(t); }
    }

    /** Tier 2 - recipient-bound (PQ): only the device's KEM secret opens it. */
    public byte[] sealAccountTo(byte[] pub, byte[] secret, byte[] recipientKemPublic) {
        try { return (byte[]) pSealTo.invoke(pub, (long) pub.length,
                secret, (long) secret.length, recipientKemPublic, (long) recipientKemPublic.length); }
        catch (Throwable t) { throw failure(t); }
    }
    public PortableAccount openAccountTo(byte[] envelope, byte[] recipientKemSecret) {
        try { return splitBlob((byte[]) pOpenTo.invoke(envelope, (long) envelope.length, recipientKemSecret, (long) recipientKemSecret.length)); }
        catch (Throwable t) { throw failure(t); }
    }

    /** Tier 3 - signed-recipient (Fortress-grade): recipient-bound + the receiver verifies the owner. */
    public byte[] sealAccountSignedTo(byte[] pub, byte[] secret, byte[] recipientKemPublic, byte[] senderSigSecret) {
        try { return (byte[]) pSealSigned.invoke(pub, (long) pub.length,
                secret, (long) secret.length, recipientKemPublic, (long) recipientKemPublic.length,
                senderSigSecret, (long) senderSigSecret.length); }
        catch (Throwable t) { throw failure(t); }
    }
    public PortableAccount openAccountSignedFrom(byte[] envelope, byte[] recipientKemSecret, byte[] senderSigPublic) {
        try { return splitBlob((byte[]) pOpenSigned.invoke(envelope, (long) envelope.length, recipientKemSecret, (long) recipientKemSecret.length,
                senderSigPublic, (long) senderSigPublic.length)); }
        catch (Throwable t) { throw failure(t); }
    }

    // -- Threshold (FROST t-of-n) accounts --------------------------------------

    /** A participant's share of a threshold account (opaque, self-describing). */
    public record ShareCard(byte[] bytes, int index, byte[] groupPublicKey, byte[] publicShare) {}

    /** Deal a t-of-n account: n share cards, any t of which can sign. */
    public ShareCard[] createThresholdAccount(int n, int t) {
        byte[] blob = invokeShort2(thCreate, (short) n, (short) t);
        int count = ((blob[0] & 0xFF) << 8) | (blob[1] & 0xFF);
        ShareCard[] cards = new ShareCard[count];
        int off = 2;
        for (int i = 0; i < count; i++) {
            int len = ((blob[off] & 0xFF) << 24) | ((blob[off+1] & 0xFF) << 16) | ((blob[off+2] & 0xFF) << 8) | (blob[off+3] & 0xFF);
            off += 4;
            byte[] card = java.util.Arrays.copyOfRange(blob, off, off + len);
            off += len;
            byte[] info = invokeResA(thInfo, card);
            int idx = ((info[0] & 0xFF) << 8) | (info[1] & 0xFF);
            cards[i] = new ShareCard(card, idx, java.util.Arrays.copyOfRange(info, 2, 34),
                                     java.util.Arrays.copyOfRange(info, 34, 66));
        }
        return cards;
    }

    /** Seal a share card for rest (ops=mem=0 -> SENSITIVE preset). */
    public byte[] sealShare(byte[] card, String passphrase, long ops, long mem) {
        try { return (byte[]) thSeal.invoke(card, (long) card.length,
                passphrase, ops, mem); }
        catch (Throwable e) { throw failure(e); }
    }
    public byte[] unsealShare(byte[] envelope, String passphrase) {
        try { return (byte[]) thUnseal.invoke(envelope, (long) envelope.length,
                passphrase); }
        catch (Throwable e) { throw failure(e); }
    }

    /** Round 1 for a card: [nonces 64][commitment 66]. Keep nonces; broadcast commitment. */
    public byte[] commit(byte[] card) {
        try { return (byte[]) thCommit.invoke(card, (long) card.length); }
        catch (Throwable e) { throw failure(e); }
    }

    /** A two-round signing ceremony over a fixed message + roster. */
    public final class Ceremony implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        Ceremony(byte[] groupPK, byte[] message, byte[][] commitments) {
            int total = 0; for (byte[] c : commitments) total += c.length;
            byte[] roster = new byte[total]; int o = 0;
            for (byte[] c : commitments) { System.arraycopy(c, 0, roster, o, c.length); o += c.length; }
            MemorySegment raw;
            try {
                raw = (MemorySegment) thCerNew.invoke(groupPK, message, (long) message.length, roster, (long) roster.length);
            } catch (Throwable e) { throw failure(e); }
            if (raw.address() == 0) throw new IllegalStateException("threshold ceremony creation failed");
            owner = new NativeHandle(raw, thCerFree); h = owner.pointer();
        }
        /** Round 2 for a card using its round-1 nonces: a 32-byte share. */
        public byte[] sign(byte[] card, byte[] nonces) {
            try { return (byte[]) thSign.invoke(h, card, (long) card.length, nonces); }
            catch (Throwable e) { throw failure(e); }
        }
        /** Attribute a share to participant [id] (public share 32 B). */
        public boolean verifyShare(int id, byte[] publicShare, byte[] sigShare) {
            try { return (int) thVerify.invoke(h, (short) id, publicShare, sigShare) == 1; }
            catch (Throwable e) { throw failure(e); }
        }
        /** Aggregate (id -> 32-byte share) pairs into a 64-byte Ed25519 signature. */
        public byte[] aggregate(int[] ids, byte[][] sigShares) {
            short[] idSeg = new short[ids.length];
            for (int i = 0; i < ids.length; i++) idSeg[i] = (short) ids[i];
            byte[] flat = new byte[sigShares.length * 32]; int o = 0;
            for (byte[] s : sigShares) { System.arraycopy(s, 0, flat, o, 32); o += 32; }
            try { return (byte[]) thAgg.invoke(h, idSeg, flat, (long) ids.length); }
            catch (Throwable e) { throw failure(e); }
        }
        @Override public void close() { owner.close(); }
    }
    public Ceremony newCeremony(byte[] groupPK, byte[] message, byte[][] commitments) {
        return new Ceremony(groupPK, message, commitments);
    }

    private byte[] invokeShort2(NativeFunction mh, short a, short b) {
        try { return (byte[]) mh.invoke(a, b); } catch (Throwable e) { throw failure(e); }
    }
    private byte[] invokeResA(NativeFunction mh, byte[] a) {
        try { return (byte[]) mh.invoke(a, (long) a.length); } catch (Throwable e) { throw failure(e); }
    }

    // -- AssuranceProfile + SealedMempool ---------------------------------------

    /** The tiers a security posture mandates at every seam. */
    public record AssuranceProfile(boolean ratcheted, boolean vrf, boolean thresholdCustody,
                                   boolean sealedMempool, byte[] sigAlgos) {}

    /** Describe a posture: 1 = standard, 2 = hardened, 3 = fortress. */
    public AssuranceProfile describeAssurance(int level) {
        byte[] b;
        try { b = (byte[]) asDescribe.invoke((short) level); }
        catch (Throwable e) { throw failure(e); }
        int n = b[4] & 0xFF;
        return new AssuranceProfile(b[0] == 1, b[1] == 1, b[2] == 1, b[3] == 1,
                                    java.util.Arrays.copyOfRange(b, 5, 5 + n));
    }

    /** Encode a transaction from its fields (e.g. to seal into a SealedMempool). */
    public byte[] encodeTx(int version, long chainId, int sigAlgo, long fee, byte[] body, byte[] author, byte[] signature) {
        try { return (byte[]) txEncode.invoke((byte) version, chainId, (byte) sigAlgo, fee,
                body, (long) body.length, author, (long) author.length, signature, (long) signature.length); }
        catch (Throwable e) { throw failure(e); }
    }
    /** Seal an encoded transaction to the proposer's hybrid-KEM public key. */
    public byte[] sealTx(byte[] txEncoded, byte[] proposerKemPublic) {
        try { return (byte[]) smSeal.invoke(txEncoded, (long) txEncoded.length,
                proposerKemPublic, (long) proposerKemPublic.length); }
        catch (Throwable e) { throw failure(e); }
    }

    /** An encrypted mempool: submissions stay sealed to the proposer until reveal. */
    public final class SealedMempool implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        SealedMempool(long capacity) {
            MemorySegment raw;
            try { raw = (MemorySegment) smNew.invoke(capacity); } catch (Throwable e) { throw failure(e); }
            owner = new NativeHandle(raw, smFree); h = owner.pointer();
        }
        public boolean add(byte[] sealedTx) {
            try { return (int) smAdd.invoke(h, sealedTx, (long) sealedTx.length) == 1; }
            catch (Throwable e) { throw failure(e); }
        }
        public long size() { try { return (long) smSize.invoke(h); } catch (Throwable e) { throw failure(e); } }
        public byte[][] reveal(byte[] proposerKemSecret, long max) {
            byte[] blob;
            try { blob = (byte[]) smReveal.invoke(h, proposerKemSecret, (long) proposerKemSecret.length, max); }
            catch (Throwable e) { throw failure(e); }
            int count = ((blob[0] & 0xFF) << 24) | ((blob[1] & 0xFF) << 16) | ((blob[2] & 0xFF) << 8) | (blob[3] & 0xFF);
            byte[][] txs = new byte[count][]; int off = 4;
            for (int i = 0; i < count; i++) {
                int len = ((blob[off] & 0xFF) << 24) | ((blob[off+1] & 0xFF) << 16) | ((blob[off+2] & 0xFF) << 8) | (blob[off+3] & 0xFF);
                off += 4; txs[i] = java.util.Arrays.copyOfRange(blob, off, off + len); off += len;
            }
            return txs;
        }
        @Override public void close() { owner.close(); }
    }
    public SealedMempool newSealedMempool(long capacity) { return new SealedMempool(capacity); }

    // -- CredentialGate (anonymous membership admission, Option A) ---------------

    /** A BBS issuer keypair (public 96 B, secret 32 B) - the chain's issuer identity. */
    public PortableAccount newBBSIssuer(byte[] keyMaterial) {
        try { return splitBlob((byte[]) bbsKeygen.invoke(keyMaterial, (long) keyMaterial.length)); }
        catch (Throwable e) { throw failure(e); }
    }

    /** A membership policy. Its canonical {@code encoded} bytes drive the gate; its
     *  {@code hash()} is meant to be committed into genesis (like an AssuranceProfile). */
    public final class CredentialPolicy {
        final byte[] encoded;
        public CredentialPolicy(long chainId, byte[] issuerPublic, byte[] header, int attributeCount, int minTier) {
            this(chainId, issuerPublic, header, attributeCount, minTier, 0);
        }
        /** mode: 0 = unlinkable (Option A), 1 = pseudonymous (Option B). */
        public CredentialPolicy(long chainId, byte[] issuerPublic, byte[] header, int attributeCount, int minTier, int mode) {
            try {
                encoded = mode == 0
                    ? (byte[]) credPolicyEncode.invoke(chainId,
                        issuerPublic, (long) issuerPublic.length, header, (long) header.length, attributeCount, (byte) minTier)
                    : (byte[]) credPolicyEncodeEx.invoke(chainId,
                        issuerPublic, (long) issuerPublic.length, header, (long) header.length, attributeCount, (byte) minTier, (byte) mode);
            } catch (Throwable e) { throw failure(e); }
        }
        public byte[] encoded() { return encoded; }
        /** The 32-byte commitment to commit into genesis. */
        /** The answer to an admission challenge wire from a peer holding credential under this policy. */
        public byte[] admissionAnswer(byte[] credential, byte[] wire) {
            return call(admAnswer, encoded, (long) encoded.length, credential, (long) credential.length, wire, (long) wire.length);
        }
        public byte[] hash() {
            try { return (byte[]) credPolicyHash.invoke(encoded, (long) encoded.length); }
            catch (Throwable e) { throw failure(e); }
        }
        /** Issuer side: assemble + BBS-sign a credential (holder-secret blob). */
        public byte[] issue(byte[] issuerSecret, byte[] memberSecret, int tier, long notAfter, int issuerEpoch) {
            try { return (byte[]) credIssue.invoke(encoded, (long) encoded.length,
                    issuerSecret, (long) issuerSecret.length, memberSecret, (long) memberSecret.length,
                    (byte) tier, notAfter, issuerEpoch); }
            catch (Throwable e) { throw failure(e); }
        }
        /** Holder side: an unlinkable presentation for (epoch, scope, challenge). */
        public byte[] present(byte[] credential, int epoch, String scope, byte[] challenge) {
            try { return (byte[]) credPresent.invoke(encoded, (long) encoded.length,
                    credential, (long) credential.length, epoch, scope, challenge, (long) challenge.length); }
            catch (Throwable e) { throw failure(e); }
        }

        // -- Option B - pseudonymous --------------------------------------------
        /** Holder step 1: derive a nym seed and blind-commit it (holder-secret blob). */
        public byte[] membershipCommit(byte[] memberSecret) {
            try { return (byte[]) membershipCommit.invoke(encoded, (long) encoded.length,
                    memberSecret, (long) memberSecret.length); }
            catch (Throwable e) { throw failure(e); }
        }
        /** Issuer step 2: blind-sign the holder's commitment (never sees the seed). */
        public byte[] blindIssue(byte[] issuerSecret, byte[] commitment, int tier, long notAfter, int issuerEpoch) {
            try { return (byte[]) blindIssue.invoke(encoded, (long) encoded.length,
                    issuerSecret, (long) issuerSecret.length, commitment, (long) commitment.length, (byte) tier, notAfter, issuerEpoch); }
            catch (Throwable e) { throw failure(e); }
        }
        /** Holder step 3: a per-epoch pseudonymous presentation. */
        public byte[] presentPseudonymous(byte[] credential, int epoch, String scope, byte[] challenge) {
            try { return (byte[]) credPresentPseud.invoke(encoded, (long) encoded.length,
                    credential, (long) credential.length, epoch, scope, challenge, (long) challenge.length); }
            catch (Throwable e) { throw failure(e); }
        }
    }

    /** The commitment is the first length-prefixed field of a membership-commit blob. */
    public static byte[] extractCommitment(byte[] membershipCommit) {
        int n = ((membershipCommit[0] & 0xFF) << 24) | ((membershipCommit[1] & 0xFF) << 16)
              | ((membershipCommit[2] & 0xFF) << 8) | (membershipCommit[3] & 0xFF);
        return java.util.Arrays.copyOfRange(membershipCommit, 4, 4 + n);
    }
    /** Holder step 3 (assemble): finalize the pseudonymous credential (holder-secret). */
    public byte[] finalizeMembership(byte[] membershipCommit, byte[] blindIssuance) {
        try { return (byte[]) finalizeMembership.invoke(membershipCommit, (long) membershipCommit.length, blindIssuance, (long) blindIssuance.length); }
        catch (Throwable e) { throw failure(e); }
    }

    /** A verifier's admission gate (holds the issuer-epoch deny-list). */
    public final class CredentialGate implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        CredentialGate(CredentialPolicy policy) {
            MemorySegment raw;
            try { raw = (MemorySegment) credGateNew.invoke(policy.encoded, (long) policy.encoded.length); }
            catch (Throwable e) { throw failure(e); }
            owner = new NativeHandle(raw, credGateFree); h = owner.pointer();
        }
        /** A fresh admission challenge for epoch: keep the nonce, send the wire message. */
        public AdmissionChallenge admissionChallenge(int epoch) {
            try {
                byte[] b = (byte[]) admChallenge.invoke(epoch);
                return new AdmissionChallenge(java.util.Arrays.copyOfRange(b, 0, 32), java.util.Arrays.copyOfRange(b, 32, b.length));
            } catch (Throwable t) { throw failure(t); }
        }
        /** Whether presentation, answering the challenge whose nonce this gate issued, admits for epoch at now. */
        public boolean admissionGranted(int epoch, byte[] nonce, byte[] presentation, long now) {
            try { return (int) admGranted.invoke(h, epoch, nonce, (long) nonce.length, presentation, (long) presentation.length, now) == 1; }
            catch (Throwable t) { throw failure(t); }
        }
        /** Bulk revocation: refuse every credential issued in this epoch. */
        public void revokeIssuerEpoch(int epoch) {
            try { credGateRevoke.invoke(h, epoch); } catch (Throwable e) { throw failure(e); }
        }
        /** Admit? Runs the full checklist. Total - a malformed presentation is a quiet false. */
        public boolean admit(int epoch, String scope, byte[] challenge, byte[] presentation, long now) {
            try { return (int) credGateAdmit.invoke(h, epoch, scope, challenge, (long) challenge.length,
                    presentation, (long) presentation.length, now) == 1; }
            catch (Throwable e) { throw failure(e); }
        }
        /** Option B: admit? Returns the 48-byte pseudonym on success, or null on reject. */
        public byte[] admitPseudonymous(int epoch, String scope, byte[] challenge, byte[] presentation, long now) {
            try {
                byte[] nym = (byte[]) credGateAdmitPseud.invoke(h, epoch, scope,
                        challenge, (long) challenge.length, presentation, (long) presentation.length, now);
                return nym.length == 0 ? null : nym;
            } catch (Throwable e) { throw failure(e); }
        }
        /** section 6.2 targeted revocation of an exact pseudonym. */
        public void revokeNym(byte[] nym) {
            try { credGateRevokeNym.invoke(h, nym, (long) nym.length); } catch (Throwable e) { throw failure(e); }
        }
        /** section 6.3 Sybil cap: record an admitted nym; true if first this (epoch, scope). */
        public boolean noteAdmission(int epoch, String scope, byte[] nym) {
            try { return (int) credGateNoteAdmission.invoke(h, epoch, scope, nym, (long) nym.length) == 1; }
            catch (Throwable e) { throw failure(e); }
        }
        @Override public void close() { owner.close(); }
    }
    public CredentialGate newCredentialGate(CredentialPolicy policy) { return new CredentialGate(policy); }

    // -- Composable chains (blueprint + registry discovery + assembly) -----------

    /** A validator BLS keypair (public 48 B, secret 32 B) from >= 32 B of key material. */
    public PortableAccount newBLSValidator(byte[] ikm) {
        try { return splitBlob((byte[]) blsKeygen.invoke(ikm, (long) ikm.length)); }
        catch (Throwable e) { throw failure(e); }
    }

    /** A declared mixture: engine / state model / proposer ids + component params. */
    public final class Blueprint {
        final byte[] encoded;
        public Blueprint(String consensus, String stateModel, String proposer, byte[] params) {
            byte[] p = params == null ? new byte[0] : params;
            try { encoded = (byte[]) bpEncode.invoke(consensus,
                    stateModel, proposer == null ? "" : proposer, p, (long) p.length); }
            catch (Throwable e) { throw failure(e); }
        }
        public byte[] encoded() { return encoded; }
        public byte[] hash() {
            try { return (byte[]) bpHash.invoke(encoded, (long) encoded.length); }
            catch (Throwable e) { throw failure(e); }
        }
    }

    private java.util.List<String> registryIds(int kind) {
        byte[] b;
        try { b = (byte[]) registryIds.invoke((byte) kind); }
        catch (Throwable e) { throw failure(e); }
        int n = ((b[0] & 0xFF) << 24) | ((b[1] & 0xFF) << 16) | ((b[2] & 0xFF) << 8) | (b[3] & 0xFF);
        var out = new java.util.ArrayList<String>(n); int off = 4;
        for (int i = 0; i < n; i++) {
            int l = ((b[off] & 0xFF) << 24) | ((b[off+1] & 0xFF) << 16) | ((b[off+2] & 0xFF) << 8) | (b[off+3] & 0xFF); off += 4;
            out.add(new String(b, off, l, java.nio.charset.StandardCharsets.UTF_8)); off += l;
        }
        return out;
    }
    public java.util.List<String> engineIds() { return registryIds(0); }
    public java.util.List<String> stateModelIds() { return registryIds(1); }
    public java.util.List<String> proposerIds() { return registryIds(2); }

    /** A minimal genesis: chain params + posture (1/2/3) + seeded state (32-byte addrs) + validators (48-byte BLS keys). */
    public byte[] buildGenesis(long chainId, long timestamp, int assuranceLevel, int stateModel,
                               byte[][] addrs, long[] balances, byte[][] validatorPks, long[] powers) {
        byte[] a = new byte[32 * addrs.length]; for (int i = 0; i < addrs.length; i++) System.arraycopy(addrs[i], 0, a, 32 * i, 32);
        byte[] k = new byte[48 * validatorPks.length]; for (int i = 0; i < validatorPks.length; i++) System.arraycopy(validatorPks[i], 0, k, 48 * i, 48);
        try { return (byte[]) genesisBuild.invoke(chainId, timestamp, (short) assuranceLevel, (byte) stateModel,
                a, balances, (long) addrs.length,
                k, powers, (long) validatorPks.length); }
        catch (Throwable e) { throw failure(e); }
    }
    /** Commit a mixture into a genesis (its hash changes: the mixture is chain identity). */
    public byte[] commitBlueprint(byte[] genesis, Blueprint b) {
        try { return (byte[]) genesisCommitBp.invoke(genesis, (long) genesis.length, b.encoded, (long) b.encoded.length); }
        catch (Throwable e) { throw failure(e); }
    }
    public byte[] genesisHash(byte[] genesis) {
        try { return (byte[]) genesisHash.invoke(genesis, (long) genesis.length); }
        catch (Throwable e) { throw failure(e); }
    }

    /** An assembled node behind the uniform propose -> (seal | mine) -> submit flow. */
    public final class Chain implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        Chain(MemorySegment raw) { owner = new NativeHandle(raw, chainFree); h = owner.pointer(); }
        public long height() { try { return (long) chainHeight.invoke(h); } catch (Throwable e) { throw failure(e); } }
        public byte[] blueprint() { try { return (byte[]) chainBlueprint.invoke(h); } catch (Throwable e) { throw failure(e); } }
        public byte[] propose(long timestamp) { try { return (byte[]) chainPropose.invoke(h, timestamp); } catch (Throwable e) { throw failure(e); } }
        /** PoS / VRF justification; empty for engines that do not seal. */
        public byte[] seal(byte[] block) { try { return (byte[]) chainSeal.invoke(h, block, (long) block.length); } catch (Throwable e) { throw failure(e); } }
        /** PoW: the solved block. */
        public byte[] mine(byte[] block) { try { return (byte[]) chainMine.invoke(h, block, (long) block.length); } catch (Throwable e) { throw failure(e); } }
        public boolean submit(byte[] block, byte[] justification) {
            byte[] j = justification == null ? new byte[0] : justification;
            try { return (int) chainSubmit.invoke(h, block, (long) block.length, j, (long) j.length) == 1; }
            catch (Throwable e) { throw failure(e); }
        }
        private long eventHandle;
        /** Buffered block events (block_finalized or block_rejected per submit) as a JSON array; empty while a hook is set. */
        public String drainEvents() { return new String(invokeRes(chainDrainEvents, h), StandardCharsets.UTF_8); }
        /** Receives every block event as one JSON object, synchronously from the submit that caused it; null removes the hook. */
        public void setEventHook(java.util.function.Consumer<String> hook) { eventHandle = hookEvents(chainSetEventHook, h, eventHandle, hook); }
        /** Prometheus text: chain height, blocks finalized and rejected, transactions applied. */
        public String metrics() { return new String(invokeRes(chainMetrics, h), StandardCharsets.UTF_8); }
        @Override public void close() {
            if (!owner.isOpen()) return;
            eventHandle = hookEvents(chainSetEventHook, h, eventHandle, null);
            owner.close();
        }

        // -- Subchains --
        /** Propose the next block on a PARENT chain, anchoring encoded anchors (ascending child id). Throws on an invalid anchor. */
        public byte[] proposeAnchored(long timestamp, byte[][] anchors) {
            byte[] blob = blobList(anchors);
            try { return (byte[]) chainProposeAnchored.invoke(h, timestamp, blob, (long) blob.length); } catch (Throwable e) { throw failure(e); }
        }
        /** BFT: this validator's precommit aggregated into a commit certificate (the justification for submit; what a parent anchors). */
        public byte[] certify(byte[] block) { try { return (byte[]) chainCertify.invoke(h, block, (long) block.length); } catch (Throwable e) { throw failure(e); } }
        /** BFT: schedule a coordinated validator-set change (48-byte keys + powers); the next proposal announces it. */
        public boolean scheduleValidators(byte[][] pks, long[] powers) {
            byte[] k = new byte[48 * pks.length];
            for (int i = 0; i < pks.length; i++) System.arraycopy(pks[i], 0, k, 48 * i, 48);
            try { return (int) chainScheduleValidators.invoke(h, k, powers, (long) pks.length) == 1; }
            catch (Throwable e) { throw failure(e); }
        }
        /** BFT: the validator set in force for the next block. */
        public java.util.List<ValidatorEntry> validators() {
            try { return decodeValidatorSet((byte[]) chainValidatorsH.invoke(h)); } catch (Throwable e) { throw failure(e); }
        }
        /** A parent's last anchored header for a child. */
        public byte[] childTip(long childChainId) { try { return (byte[]) chainChildTip.invoke(h, childChainId); } catch (Throwable e) { throw failure(e); } }
        /** A proof hop from this parent's current registry into a child. */
        public byte[] subchainHop(long childChainId) { try { return (byte[]) chainSubchainHop.invoke(h, childChainId); } catch (Throwable e) { throw failure(e); } }
        /** State-inclusion proof for a 32-byte address on this account-model chain. */
        public byte[] proveAccount(byte[] address) { try { return (byte[]) chainProveAccount.invoke(h, address); } catch (Throwable e) { throw failure(e); } }
        /** The chain id this chain runs. */
        public long chainId() { try { return (long) chainChainId.invoke(h); } catch (Throwable e) { throw failure(e); } }
        /** The committed 32 byte state root. */
        public byte[] stateRoot() { return call(chainStateRoot, h); }
        /** Queues a signed, encoded transaction for the next proposal, validated against the chain and the earlier queued ones; returns the txid. */
        public byte[] addTx(byte[] tx) { return call(chainAddTx, h, tx, (long) tx.length); }
        /** Transactions waiting for the next proposal. */
        public long pendingCount() { try { return (long) chainPendingCount.invoke(h); } catch (Throwable e) { throw failure(e); } }
        /** Signs a record write with a 64 byte Ed25519 secret (nonce from the chain) and queues it; returns the txid. */
        public byte[] write(byte[] secret, byte[] key, RecordOp op, byte[] value) {
            byte[] author = addressOf(java.util.Arrays.copyOfRange(secret, 32, 64));
            return addTx(signRecordTx(chainId(), recordNonce(author), key, op, value, secret));
        }
        /** Signs a record write with the key store account at from (the secret stays in the engine) and queues it. */
        public byte[] writeFromStore(KeyStore store, byte[] from, byte[] key, RecordOp op, byte[] value) {
            return addTx(store.signRecord(chainId(), from, recordNonce(from), key, op, value));
        }
        /** The committed record at key, or null when none exists (record model chains only). */
        public RecordEntry record(byte[] key) {
            try { return decodeRecord(call(chainRecord, h, key), false).entry(); }
            catch (RuntimeException e) { if (String.valueOf(e.getMessage()).contains("no such record")) return null; throw e; }
        }
        /** The next nonce an author must use on this record chain, counting queued writes. */
        public long recordNonce(byte[] address) { try { return (long) chainRecordNonce.invoke(h, address); } catch (Throwable e) { throw failure(e); } }
        /** A state inclusion proof for the record at key; verify with verifyStateProof(stateRoot(), proof). */
        public byte[] proveRecord(byte[] key) { return call(chainProveRecord, h, key); }

        /** Propose the next block on a parent with a dynamic policy: anchors (ascending child id) and signed registry operations, applied operations first. Throws with the reason on an invalid anchor or operation. */
        public byte[] proposeSubchain(long timestamp, byte[][] anchors, byte[][] ops) {
            byte[] a = optionalList(anchors), o = optionalList(ops);
            return call(chainProposeSubchain, h, timestamp, a, (long) a.length, o, (long) o.length);
        }
        /** The dynamic registry's record count, open count and authority epoch, or null when this chain has no dynamic policy. */
        public RegistryCounts registryCounts() {
            try (Arena call = Arena.ofConfined()) {
                MemorySegment c = call.allocate(JAVA_INT, 3);
                if ((int) chainRegistryCounts.invoke(h, c, c.asSlice(4), c.asSlice(8)) != 1) return null;
                return new RegistryCounts(Integer.toUnsignedLong(c.getAtIndex(JAVA_INT, 0)), Integer.toUnsignedLong(c.getAtIndex(JAVA_INT, 1)), Integer.toUnsignedLong(c.getAtIndex(JAVA_INT, 2)));
            } catch (Throwable e) { throw failure(e); }
        }
        /** The current record of a child; throws when this chain has no dynamic policy or the child was never registered. */
        public ChildRecord childRecord(long childChainId) { return decodeChildRecord(call(chainChildRecord, h, childChainId)); }
        /** A proof that a child's record is committed by this parent's current subchain root. */
        public byte[] childProof(long childChainId) { return call(chainChildProof, h, childChainId); }
        /** A proof hop into a child tagged with its kind (HOP_FLAT or HOP_RECORD) in its first byte. */
        public byte[] subchainHopV2(long childChainId) { return call(chainSubchainHopV2, h, childChainId); }

        /** The current tip header (the genesis header before any block). */
        public byte[] tip() { return call(chainTipH, h); }
        /** Everything this chain needs to resume: ledger, tip receipts, consensus state and the archive when enabled. Holds no secret key; queued transactions are not included. */
        public byte[] snapshot() { return call(chainSnapshotH, h); }
        /** Keep every block committed from now on with its certificate (and so in snapshots). False when the engine is not BFT. */
        public boolean enableArchive() { try { return (int) chainArchiveEnable.invoke(h) == 1; } catch (Throwable e) { throw failure(e); } }
        /** The archived height range, or null when the archive holds no block. */
        public ArchiveRange archiveRange() {
            try (Arena call = Arena.ofConfined()) {
                MemorySegment r = call.allocate(JAVA_LONG, 2);
                if ((int) chainArchiveRange.invoke(h, r, r.asSlice(8)) != 1) return null;
                return new ArchiveRange(r.getAtIndex(JAVA_LONG, 0), r.getAtIndex(JAVA_LONG, 1));
            } catch (Throwable e) { throw failure(e); }
        }
        /** The archived encoded block at a height; throws when absent. */
        public byte[] archivedBlock(long height) { return call(chainArchivedBlock, h, height); }
        /** The commit certificate that finalized the archived block at a height. */
        public byte[] archivedCertificate(long height) { return call(chainArchivedCert, h, height); }
        /** Drop archived blocks below a height; returns how many were dropped. */
        public long pruneArchive(long height) { try { return (long) chainArchivePrune.invoke(h, height); } catch (Throwable e) { throw failure(e); } }
    }

    /** The canonical ValidatorSet encoding: [count]([len][pk][power u64])x. */
    static java.util.List<ValidatorEntry> decodeValidatorSet(byte[] b) {
        java.nio.ByteBuffer bb = java.nio.ByteBuffer.wrap(b);
        int n = bb.getInt(); var out = new java.util.ArrayList<ValidatorEntry>(n);
        for (int i = 0; i < n; i++) { byte[] pk = new byte[bb.getInt()]; bb.get(pk); out.add(new ValidatorEntry(pk, bb.getLong())); }
        return out;
    }
    static byte[] encodeValidatorSet(java.util.List<ValidatorEntry> vs) {
        int n = 4; for (var v : vs) n += 4 + v.publicKey().length + 8;
        java.nio.ByteBuffer bb = java.nio.ByteBuffer.allocate(n).putInt(vs.size());
        for (var v : vs) bb.putInt(v.publicKey().length).put(v.publicKey()).putLong(v.power());
        return bb.array();
    }
    /** A header, its certificate, and the set in force at its height. */
    public record Checkpoint(byte[] header, byte[] certificate, java.util.List<ValidatorEntry> validators) {}
    public static final int SKIP_REFUSED = 0, SKIP_ACCEPTED = 1, SKIP_INSUFFICIENT_OVERLAP = 2;

    /** A light client: follows a header chain with certificates only. Sequential accept plus the
     *  OVERLAP (skipping) rule - acceptSkipping jumps to a far header when its own set certifies it
     *  and the signers hold more than the trust level (default 1/3) of the set the client already
     *  trusts; syncTo bisects when the overlap is too thin. */
    public final class LightClient implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        LightClient(long chainId, java.util.List<ValidatorEntry> validators, byte[] trustedHeader) {
            byte[] vs = encodeValidatorSet(validators);
            MemorySegment raw;
            try { raw = (MemorySegment) lcNew.invoke(chainId, vs, (long) vs.length, trustedHeader, (long) trustedHeader.length); } catch (Throwable e) { throw failure(e); }
            if (raw.address() == 0) throw new IllegalArgumentException("light client: malformed validator set or header");
            owner = new NativeHandle(raw, lcFree); h = owner.pointer();
        }
        public long height() { try { return (long) lcHeight.invoke(h); } catch (Throwable e) { throw failure(e); } }
        public byte[] tip() { try { return (byte[]) lcTip.invoke(h); } catch (Throwable e) { throw failure(e); } }
        public java.util.List<ValidatorEntry> validators() { try { return decodeValidatorSet((byte[]) lcValidators.invoke(h)); } catch (Throwable e) { throw failure(e); } }
        public void setTrustLevel(int numerator, int denominator) { try { lcSetTrust.invoke(h, numerator, denominator); } catch (Throwable e) { throw failure(e); } }
        public void setMaxSkip(long blocks) { try { lcSetMaxSkip.invoke(h, blocks); } catch (Throwable e) { throw failure(e); } }
        public boolean accept(byte[] header, byte[] certificate) {
            try { return (int) lcAccept.invoke(h, header, (long) header.length, certificate, (long) certificate.length) == 1; } catch (Throwable e) { throw failure(e); }
        }
        public int acceptSkipping(Checkpoint cp) {
            byte[] vs = encodeValidatorSet(cp.validators());
            try { return (int) lcAcceptSkipping.invoke(h, cp.header(), (long) cp.header().length, cp.certificate(), (long) cp.certificate().length, vs, (long) vs.length); } catch (Throwable e) { throw failure(e); }
        }
        /** Bisection: fetch(height) -> checkpoint or null. Throws on a hard refusal / missing checkpoint. */
        public void syncTo(Checkpoint target, long targetHeight, java.util.function.LongFunction<Checkpoint> fetch) {
            var stack = new java.util.ArrayDeque<Object[]>(); stack.push(new Object[]{target, targetHeight});
            for (int n = 0; !stack.isEmpty(); n++) {
                if (n > 128) throw new IllegalStateException("light client: bisection exceeded its fetch budget");
                Object[] top = stack.peek(); Checkpoint cp = (Checkpoint) top[0]; long hi = (Long) top[1];
                int r = acceptSkipping(cp);
                if (r == SKIP_ACCEPTED) { stack.pop(); continue; }
                if (r != SKIP_INSUFFICIENT_OVERLAP) throw new IllegalStateException("light client: checkpoint refused");
                long lo = height();
                if (hi - lo <= 1) throw new IllegalStateException("light client: insufficient overlap and no intermediate header");
                long mid = lo + (hi - lo) / 2;
                Checkpoint m = fetch.apply(mid);
                if (m == null) throw new IllegalStateException("light client: checkpoint unavailable at " + mid);
                stack.push(new Object[]{m, mid});
            }
        }
        @Override public void close() { owner.close(); }
    }
    public LightClient newLightClient(long chainId, java.util.List<ValidatorEntry> validators, byte[] trustedHeader) { return new LightClient(chainId, validators, trustedHeader); }

    // -- Chain tree: declare a FAMILY of chains and drive it together ----------
    /** One chain of a family; children are subchains (must be BFT). secret = null for a validator this process does not hold. */
    public static final class TreeNode {
        public long chainId; public Blueprint blueprint; public int assuranceLevel = 1;
        public byte[][] accountAddrs = new byte[0][]; public long[] balances = new long[0];
        public byte[][] validatorPks = new byte[0][]; public byte[][] validatorSecrets = null; public long[] powers = new long[0];
        public int maxAnchorsPerBlock = 0, maxHeadersPerAnchor = 0;
        public java.util.List<TreeNode> children = new java.util.ArrayList<>();
        public TreeNode(long chainId) { this.chainId = chainId; }
        public TreeNode validators(byte[][] pks, byte[][] secrets, long[] pw) { validatorPks = pks; validatorSecrets = secrets; powers = pw; return this; }
        public TreeNode accounts(byte[][] addrs, long[] bal) { accountAddrs = addrs; balances = bal; return this; }
        public TreeNode child(TreeNode c) { children.add(c); return this; }
    }
    public byte[] encodeTreeNode(TreeNode n) {
        byte[] bp = (n.blueprint == null ? new Blueprint("bft", "account", "", null) : n.blueprint).encoded();
        byte[] addrs = new byte[32 * n.accountAddrs.length]; for (int i = 0; i < n.accountAddrs.length; i++) System.arraycopy(n.accountAddrs[i], 0, addrs, 32 * i, 32);
        byte[] pks = new byte[48 * n.validatorPks.length]; for (int i = 0; i < n.validatorPks.length; i++) System.arraycopy(n.validatorPks[i], 0, pks, 48 * i, 48);
        byte[] secrets = new byte[32 * n.validatorPks.length];
        if (n.validatorSecrets != null) for (int i = 0; i < n.validatorPks.length; i++) if (n.validatorSecrets[i] != null) System.arraycopy(n.validatorSecrets[i], 0, secrets, 32 * i, 32);
        byte[][] kids = new byte[n.children.size()][]; for (int i = 0; i < kids.length; i++) kids[i] = encodeTreeNode(n.children.get(i));
        byte[] blob = blobList(kids);
        return call(treeNodeEncode, n.chainId, bp, (long) bp.length, (short) n.assuranceLevel, addrs, n.balances, (long) n.accountAddrs.length,
                pks, secrets, n.powers, (long) n.validatorPks.length, (short) n.maxAnchorsPerBlock, (short) n.maxHeadersPerAnchor, blob, (long) blob.length);
    }
    /** Why a spec is structurally invalid ("" = valid). */
    public String chainTreeSpecError(byte[] spec) { return new String(call(treeSpecError, spec, (long) spec.length)); }

    private static final java.util.Map<Long, ChainTree> TREES = new java.util.concurrent.ConcurrentHashMap<>();
    @SuppressWarnings("unused")
    private static void treeFinalizedUpcall(MemorySegment ctx, long chainId, MemorySegment block, long len) {
        ChainTree t = TREES.get(ctx.address());
        if (t == null || t.onFinalized == null) return;
        try { t.onFinalized.accept(chainId, block.reinterpret(len).toArray(JAVA_BYTE)); } catch (Throwable e) { callbackFailed(e); }
    }
    @SuppressWarnings("unused")
    private static int treeTxSourceUpcall(MemorySegment ctx, long chainId, long ts, MemorySegment out, long cap, MemorySegment outLen) {
        ChainTree t = TREES.get(ctx.address()); if (t == null || t.txSource == null) return 0;
        byte[] blob;
        try { byte[][] txs = t.txSource.apply(chainId, ts); blob = blobList(txs == null ? new byte[0][] : txs); }
        catch (Throwable e) { callbackFailed(e); return 0; }
        if (blob.length > cap) return 0;
        MemorySegment.copy(blob, 0, out.reinterpret(cap), JAVA_BYTE, 0, blob.length); outLen.reinterpret(8).set(JAVA_LONG, 0, (long) blob.length); return 1;
    }
    /** A built family driven in-process: produce() anchors children upward; proveAccount() proves any descendant from the root. */
    public final class ChainTree implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h; private final long handle;
        public java.util.function.BiConsumer<Long, byte[]> onFinalized;
        public java.util.function.BiFunction<Long, Long, byte[][]> txSource;
        ChainTree(TreeNode root) {
            byte[] spec = encodeTreeNode(root);
            String err = chainTreeSpecError(spec);
            if (!err.isEmpty()) throw new IllegalArgumentException("chain tree: " + err);
            MemorySegment raw;
            try { raw = (MemorySegment) treeBuild.invoke(spec, (long) spec.length); } catch (Throwable e) { throw failure(e); }
            if (raw.address() == 0) throw new IllegalArgumentException("chain tree: build rejected (unknown mixture or posture-forbidden engine)");
            owner = new NativeHandle(raw, treeFree); h = owner.pointer();
            handle = attachHooks();
        }
        ChainTree(TreeNode root, byte[] snapshot) {
            byte[] spec = encodeTreeNode(root);
            MemorySegment raw;
            try { raw = (MemorySegment) treeRestore.invoke(spec, (long) spec.length, snapshot, (long) snapshot.length); } catch (Throwable e) { throw failure(e); }
            if (raw.address() == 0) throw new IllegalArgumentException("chain tree: restore refused (another family, or a malformed snapshot)");
            owner = new NativeHandle(raw, treeFree); h = owner.pointer();
            handle = attachHooks();
        }
        private long attachHooks() {
            long handle = NEXT_HANDLE.getAndIncrement(); TREES.put(handle, this);
            MemorySegment fin = upcall("treeFinalizedUpcall", java.lang.invoke.MethodType.methodType(void.class, MemorySegment.class, long.class, MemorySegment.class, long.class),
                    FunctionDescriptor.ofVoid(ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
            MemorySegment tx = upcall("treeTxSourceUpcall", java.lang.invoke.MethodType.methodType(int.class, MemorySegment.class, long.class, long.class, MemorySegment.class, long.class, MemorySegment.class),
                    FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS));
            try { treeSetFinalized.invoke(h, fin, MemorySegment.ofAddress(handle)); treeSetTxSource.invoke(h, tx, MemorySegment.ofAddress(handle)); } catch (Throwable e) { throw failure(e); }
            return handle;
        }
        public long[] chainIds() { byte[] b = call(treeChainIds, h); java.nio.ByteBuffer bb = java.nio.ByteBuffer.wrap(b); int n = bb.getInt(); long[] out = new long[n]; for (int i = 0; i < n; i++) out[i] = bb.getLong(); return out; }
        public long height(long chainId) { try { return (long) treeHeight.invoke(h, chainId); } catch (Throwable e) { throw failure(e); } }
        public byte[] genesis(long chainId) { return call(treeGenesis, h, chainId); }
        public byte[] tip(long chainId) { return call(treeTip, h, chainId); }
        public int pendingAnchors(long chainId) { try { return (int) treePending.invoke(h, chainId); } catch (Throwable e) { throw failure(e); } }
        public byte[] produce(long chainId, long timestamp) { return call(treeProduce, h, chainId, timestamp); }
        public byte[] proveAccount(long chainId, byte[] address) { return call(treeProve, h, chainId, address); }
        public boolean verify(byte[] proof) { try { return (int) treeVerify.invoke(h, proof, (long) proof.length) == 1; } catch (Throwable e) { throw failure(e); } }
        /** The whole family as one blob: every node's chain snapshot. Holds no secret key. */
        public byte[] snapshot() { return call(treeSnapshot, h); }
        @Override public void close() { owner.close(); TREES.remove(handle); }
    }
    public ChainTree buildChainTree(TreeNode root) { return new ChainTree(root); }
    /** Rebuild a family from the SAME root node it was built from and a ChainTree snapshot. Hooks are not restored; set them again. */
    public ChainTree restoreChainTree(TreeNode root, byte[] snapshot) { return new ChainTree(root, snapshot); }

    // -- Subchains: a parent block anchors a child chain's finalized headers ----
    // (docs/design/SUBCHAINS.md). Register a child at the parent's genesis by its
    // genesis HEADER + fixed validator set; anchor its certified headers; prove a
    // state entry on a descendant from the parent's header. v1 anchors BFT children.

    /** [count u32]([len u32][bytes])x - the C ABI's blob-list convention. */
    static byte[] blobList(byte[][] items) {
        int n = 4; for (byte[] it : items) n += 4 + it.length;
        java.nio.ByteBuffer b = java.nio.ByteBuffer.allocate(n).putInt(items.length);
        for (byte[] it : items) b.putInt(it.length).put(it);
        return b.array();
    }
    private byte[] call(NativeFunction mh, Object... args) {
        try { return (byte[]) mh.invoke(args); } catch (Throwable e) { throw failure(e); }
    }
    /** A genesis's genesis HEADER - the identity a parent registers a child by. */
    public byte[] genesisHeader(byte[] genesis) { return call(genesisHeaderH, genesis, (long) genesis.length); }
    /** Encode a child registration (48-byte BLS keys; maxDepth = the child's own subtree depth, 0 = leaf). */
    public byte[] encodeChildRegistration(long chainId, byte[] genesisHeader, byte[][] validatorPks, long[] powers, int maxDepth) {
        byte[] k = new byte[48 * validatorPks.length];
        for (int i = 0; i < validatorPks.length; i++) System.arraycopy(validatorPks[i], 0, k, 48 * i, 48);
        return call(childRegEncode, chainId, genesisHeader, (long) genesisHeader.length, k, powers, (long) validatorPks.length, (byte) maxDepth);
    }
    /** Encode a parent's subchain policy from encoded registrations (ascending, unique chain ids). 0 = unlimited. */
    public byte[] encodeSubchainPolicy(int maxChildren, int maxDepth, int maxAnchorsPerBlock, int maxHeadersPerAnchor, byte[][] registrations) {
        byte[] blob = blobList(registrations);
        return call(subchainPolicyEncode, (short) maxChildren, (byte) maxDepth, (short) maxAnchorsPerBlock, (short) maxHeadersPerAnchor, blob, (long) blob.length);
    }
    /** Commit a policy into a genesis (this chain becomes a PARENT; its hash changes). Throws on an invalid policy. */
    public byte[] commitSubchainPolicy(byte[] genesis, byte[] policy) { return call(genesisCommitSubchains, genesis, (long) genesis.length, policy, (long) policy.length); }
    /** Bind a child genesis to its parent (id + 32-byte parent genesis hash); the child can never be re-parented. */
    public byte[] commitParentBinding(byte[] genesis, long parentChainId, byte[] parentGenesisHash) { return call(genesisCommitBinding, genesis, (long) genesis.length, parentChainId, parentGenesisHash); }
    public byte[] blockHeader(byte[] block) { return call(blockHeaderH, block, (long) block.length); }
    /** A header's 32-byte subchain root (zero below version 3). */
    public byte[] headerSubchainRoot(byte[] header) { return call(headerSubchainRootH, header, (long) header.length); }
    public byte[] certifiedHeader(byte[] header, byte[] certificate) { return call(certifiedHeaderEncode, header, (long) header.length, certificate, (long) certificate.length); }
    /** An anchor: one child's CONSECUTIVE certified headers. */
    public byte[] encodeAnchor(long childChainId, byte[][] certifiedHeaders) { byte[] blob = blobList(certifiedHeaders); return call(anchorEncode, childChainId, blob, (long) blob.length); }
    /** A cross-chain proof: hops (parent -> ... -> the chain holding the entry) + that chain's state proof. */
    public byte[] encodeSubchainProof(byte[][] hops, byte[] stateProof) { byte[] blob = blobList(hops); return call(subchainProofEncode, blob, (long) blob.length, stateProof, (long) stateProof.length); }
    /** Whether the proof is committed under the parent's 32-byte subchain root all the way down and its state proof holds. */
    public boolean verifySubchainProof(byte[] parentSubchainRoot, byte[] proof) {
        if (parentSubchainRoot.length != 32) return false;
        try { return (int) subchainProofVerify.invoke(parentSubchainRoot, proof, (long) proof.length) == 1; } catch (Throwable e) { throw failure(e); }
    }
    /** BLAKE3-256 of a message (32 bytes). */
    public byte[] hash(byte[] message) { return call(hashH, message, (long) message.length); }

    /** Signature schemes a registrar key may use (the transaction schemes). */
    public static final int SIG_ED25519 = 1, SIG_HYBRID = 2, SIG_SLH_DSA = 4;
    /** Child record statuses. */
    public static final int CHILD_OPEN = 1, CHILD_CLOSED = 2;
    /** Proof hop kinds of a version 2 cross-chain proof. */
    public static final int HOP_FLAT = 1, HOP_RECORD = 2;

    /** A key allowed to authorise registry operations: a signature scheme and its public key. */
    public record Registrar(int sigAlgo, byte[] publicKey) {}
    /** The sizes and authority epoch of a dynamic registry. */
    public record RegistryCounts(long records, long open, long authorityEpoch) {}
    /** The archived height range of a chain. */
    public record ArchiveRange(long first, long last) {}
    /** One child's entry in a dynamic registry: what the parent commits about it and what a proof carries. */
    public record ChildRecord(long index, long chainId, int status, int maxDepth, byte[] genesisHeaderHash,
                              long registeredHeight, long closedHeight, long tipHeight, byte[] tipHash,
                              byte[] tipStateRoot, byte[] tipSubchainRoot, byte[] vsetHash, byte[] tipVsetHash, byte[] encoded) {
        public boolean isOpen() { return status == CHILD_OPEN; }
    }
    static final int CHILD_RECORD_SIZE = 230;
    /** Parse the fixed 230 byte record layout. */
    public static ChildRecord decodeChildRecord(byte[] b) {
        if (b.length != CHILD_RECORD_SIZE) throw new IllegalArgumentException("child record: must be 230 bytes");
        java.nio.ByteBuffer bb = java.nio.ByteBuffer.wrap(b);
        java.util.function.IntFunction<byte[]> cut = from -> java.util.Arrays.copyOfRange(b, from, from + 32);
        return new ChildRecord(Integer.toUnsignedLong(bb.getInt(0)), bb.getLong(4), b[12] & 0xFF, b[13] & 0xFF, cut.apply(14),
                bb.getLong(46), bb.getLong(54), bb.getLong(62), cut.apply(70), cut.apply(102), cut.apply(134), cut.apply(166), cut.apply(198), b.clone());
    }

    /** A parent's version 2 policy. maxChildren bounds OPEN children; 0 is unlimited for every bound. No registrars with threshold 0 is a registry sealed at genesis. registrations are encoded child registrations, ascending and unique by chain id. */
    public static final class DynamicSubchainPolicy {
        public int maxDepth; public long maxChildren; public int maxAnchorsPerBlock, maxHeadersPerAnchor, maxOpsPerBlock, threshold;
        public java.util.List<Registrar> registrars = new java.util.ArrayList<>();
        public byte[][] registrations = new byte[0][];
    }
    static byte[] optionalList(byte[][] items) { return items == null || items.length == 0 ? new byte[0] : blobList(items); }
    /** Canonically encode one registrar. */
    public byte[] encodeRegistrar(Registrar r) { return call(registrarEncode, (byte) r.sigAlgo(), r.publicKey(), (long) r.publicKey().length); }
    private byte[] encodeRegistrars(java.util.List<Registrar> registrars) {
        byte[][] items = new byte[registrars.size()][];
        for (int i = 0; i < items.length; i++) items[i] = encodeRegistrar(registrars.get(i));
        return optionalList(items);
    }
    /** Encode a dynamic policy; commit it with commitSubchainPolicy. */
    public byte[] encodeDynamicSubchainPolicy(DynamicSubchainPolicy p) {
        byte[] regs = encodeRegistrars(p.registrars), kids = optionalList(p.registrations);
        return call(dynPolicyEncode, (byte) p.maxDepth, (int) p.maxChildren, (short) p.maxAnchorsPerBlock, (short) p.maxHeadersPerAnchor,
                (short) p.maxOpsPerBlock, (byte) p.threshold, regs, (long) regs.length, kids, (long) kids.length);
    }
    /** The canonical 32 byte hash of an encoded header of any version (what a record's tipHash and genesisHeaderHash hold). */
    public byte[] encodedHeaderHash(byte[] header) { return call(encodedHeaderHashH, header, (long) header.length); }
    /** An UNSIGNED operation registering a child (an encoded child registration), valid in authorityEpoch up to parent height validUntil (0 = no expiry). */
    public byte[] opRegister(long authorityEpoch, long validUntil, byte[] registration) {
        return call(opRegisterH, (int) authorityEpoch, validUntil, registration, (long) registration.length);
    }
    /** An UNSIGNED operation closing a child at its recorded tip (height and 32 byte header hash, as childRecord reports them). */
    public byte[] opClose(long authorityEpoch, long validUntil, long chainId, long finalHeight, byte[] finalTipHash) {
        if (finalTipHash.length != 32) throw new IllegalArgumentException("operation: final tip hash must be 32 bytes");
        return call(opCloseH, (int) authorityEpoch, validUntil, chainId, finalHeight, finalTipHash);
    }
    /** An UNSIGNED operation replacing the registrar set; applying it increments the authority epoch, voiding every operation signed for the old one. */
    public byte[] opSetRegistrars(long authorityEpoch, long validUntil, int threshold, java.util.List<Registrar> registrars) {
        byte[] regs = encodeRegistrars(registrars);
        return call(opSetRegistrarsH, (int) authorityEpoch, validUntil, (byte) threshold, regs, (long) regs.length);
    }
    /** The 32 byte digest registrars sign for an operation on the parent identified by its chain id and genesis hash. */
    public byte[] opDigest(byte[] op, long parentChainId, byte[] parentGenesisHash) {
        if (parentGenesisHash.length != 32) throw new IllegalArgumentException("operation: parent genesis hash must be 32 bytes");
        return call(opDigestH, op, (long) op.length, parentChainId, parentGenesisHash);
    }
    /** Sign an operation as registrar registrarIndex and return it with that approval added; throws if that registrar already approved. */
    public byte[] signOp(byte[] op, long parentChainId, byte[] parentGenesisHash, int registrarIndex, int sigAlgo, byte[] secret) {
        if (parentGenesisHash.length != 32) throw new IllegalArgumentException("operation: parent genesis hash must be 32 bytes");
        return call(opSignH, op, (long) op.length, parentChainId, parentGenesisHash, (short) registrarIndex, (byte) sigAlgo, secret, (long) secret.length);
    }
    /** Add an approval whose signature over opDigest was made elsewhere. */
    public byte[] addOpApproval(byte[] op, int registrarIndex, byte[] signature) {
        return call(opAddApprovalH, op, (long) op.length, (short) registrarIndex, signature, (long) signature.length);
    }
    /** Verify a child proof against a 32 byte version 4 subchain root from a trusted parent header and return the proven record; throws on a bad proof. */
    public ChildRecord verifyChildProof(byte[] subchainRoot, byte[] proof) {
        if (subchainRoot.length != 32) throw new IllegalArgumentException("child proof: subchain root must be 32 bytes");
        return decodeChildRecord(call(childProofVerify, subchainRoot, proof, (long) proof.length));
    }
    /** The next anchor parent can take for child, from the child's archive (enableArchive) and the parent's recorded tip, at most limit headers (0 = the policy bound); null when nothing is pending. */
    public byte[] pendingAnchor(Chain parent, Chain child, int limit) {
        byte[] b = call(chainPendingAnchor, parent.h, child.h, (short) limit);
        return b.length == 0 ? null : b;
    }
    /** A cross-chain proof through any mixture of parents: tagged hops (top parent first) and the last chain's state proof. */
    public byte[] encodeSubchainProofV2(byte[][] hops, byte[] stateProof) {
        byte[] blob = optionalList(hops);
        return call(subchainProofV2Encode, blob, (long) blob.length, stateProof, (long) stateProof.length);
    }
    /** Whether a version 2 proof is committed under the parent's 32 byte subchain root all the way down and its state proof holds. */
    public boolean verifySubchainProofV2(byte[] parentSubchainRoot, byte[] proof) {
        if (parentSubchainRoot.length != 32) return false;
        try { return (int) subchainProofV2Verify.invoke(parentSubchainRoot, proof, (long) proof.length) == 1; } catch (Throwable e) { throw failure(e); }
    }

    /** Rebuild a chain from the genesis it was assembled from and a Chain snapshot, as validator me. Throws IllegalArgumentException with the reason on a refused snapshot. */
    public Chain restoreChain(byte[] genesis, int me, byte[] blsPub, byte[] blsSec, byte[] snapshot) {
        MemorySegment h;
        try { h = (MemorySegment) chainRestoreH.invoke(genesis, (long) genesis.length, me, blsPub, (long) blsPub.length, blsSec, (long) blsSec.length, snapshot, (long) snapshot.length); }
        catch (Throwable e) { throw failure(e); }
        if (h.address() != 0) return new Chain(h);
        String reason = chainSnapshotError(genesis, snapshot);
        throw new IllegalArgumentException(reason.isEmpty() ? "chain restore refused" : "chain restore refused: " + reason);
    }
    /** Why restoreChain would refuse a snapshot under a genesis; the empty string means it would be accepted. */
    public String chainSnapshotError(byte[] genesis, byte[] snapshot) {
        return new String(call(chainSnapshotErrorH, genesis, (long) genesis.length, snapshot, (long) snapshot.length), StandardCharsets.UTF_8);
    }

    // -- Foreign components (engines / proposers implemented in Java) ------------

    /** A consensus engine implemented in Java, plugged into a mixture by id. The
     *  consensus pipeline stays native; Java supplies the JUSTIFICATION policy.
     *  Both methods run synchronously inside consensus and MUST be deterministic
     *  (no clock, no randomness) and must not call back into the chain. */
    public interface ForeignEngine {
        /** The justification for a block this node proposed (<= 4096 B), or null to refuse. */
        byte[] justify(byte[] block);
        boolean verify(byte[] block, byte[] justification);
    }
    public interface ForeignProposer { int propose(long height, int validators); }

    private static final java.util.Map<Long, Object> FOREIGN = new java.util.concurrent.ConcurrentHashMap<>();
    private static final java.util.concurrent.atomic.AtomicLong NEXT_HANDLE = new java.util.concurrent.atomic.AtomicLong(1);

    @SuppressWarnings("unused")
    private static int justifyUpcall(MemorySegment ctx, MemorySegment block, long len, MemorySegment out, long cap, MemorySegment outLen) {
        Object o = FOREIGN.get(ctx.address());
        if (!(o instanceof ForeignEngine e)) return 0;
        byte[] j;
        try { j = e.justify(block.reinterpret(len).toArray(JAVA_BYTE)); } catch (Throwable t) { callbackFailed(t); return 0; }
        if (j == null || j.length > cap) return 0;
        MemorySegment.copy(j, 0, out.reinterpret(cap), JAVA_BYTE, 0, j.length);
        outLen.reinterpret(8).set(JAVA_LONG, 0, (long) j.length);
        return 1;
    }
    @SuppressWarnings("unused")
    private static int verifyUpcall(MemorySegment ctx, MemorySegment block, long len, MemorySegment just, long jlen) {
        Object o = FOREIGN.get(ctx.address());
        if (!(o instanceof ForeignEngine e)) return 0;
        try { return e.verify(block.reinterpret(len).toArray(JAVA_BYTE), just.reinterpret(jlen).toArray(JAVA_BYTE)) ? 1 : 0; }
        catch (Throwable t) { callbackFailed(t); return 0; }
    }
    @SuppressWarnings("unused")
    private static int proposerUpcall(MemorySegment ctx, long height, int validators) {
        Object o = FOREIGN.get(ctx.address());
        if (!(o instanceof ForeignProposer p)) return 0;
        try { return p.propose(height, validators); } catch (Throwable t) { callbackFailed(t); return 0; }
    }
    private static final java.util.Map<String, MemorySegment> STUBS = new java.util.concurrent.ConcurrentHashMap<>();
    /** The function pointer of a static callback, made once per process: the context argument tells instances apart. */
    private static MemorySegment upcall(String name, java.lang.invoke.MethodType type, FunctionDescriptor fd) {
        return STUBS.computeIfAbsent(name, key -> {
            try {
                var mh = java.lang.invoke.MethodHandles.lookup().findStatic(Aviary.class, key, type);
                return Linker.nativeLinker().upcallStub(mh, fd, Arena.global());
            } catch (ReflectiveOperationException e) { throw new IllegalStateException(e); }
        });
    }
    /** An exception that left a callback would end the process, so it goes to the thread's handler and the engine sees a refusal. */
    private static void callbackFailed(Throwable t) {
        Thread thread = Thread.currentThread();
        try { thread.getUncaughtExceptionHandler().uncaughtException(thread, t); } catch (Throwable ignored) {}
    }

    /** Register a Java {@link ForeignEngine} under id (chain identity - never rename). */
    public boolean registerEngine(String id, ForeignEngine engine, boolean grindProof) {
        long h = NEXT_HANDLE.getAndIncrement();
        FOREIGN.put(h, engine);
        MemorySegment j = upcall("justifyUpcall",
                java.lang.invoke.MethodType.methodType(int.class, MemorySegment.class, MemorySegment.class, long.class, MemorySegment.class, long.class, MemorySegment.class),
                FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG, ADDRESS));
        MemorySegment v = upcall("verifyUpcall",
                java.lang.invoke.MethodType.methodType(int.class, MemorySegment.class, MemorySegment.class, long.class, MemorySegment.class, long.class),
                FunctionDescriptor.of(JAVA_INT, ADDRESS, ADDRESS, JAVA_LONG, ADDRESS, JAVA_LONG));
        try { return (int) regAddEngine.invoke(id, j, v, MemorySegment.ofAddress(h), grindProof ? 1 : 0) == 1; }
        catch (Throwable e) { throw failure(e); }
    }
    /** Register a Java proposer policy under id. Must be deterministic. */
    public boolean registerProposer(String id, ForeignProposer policy) {
        long h = NEXT_HANDLE.getAndIncrement();
        FOREIGN.put(h, policy);
        MemorySegment p = upcall("proposerUpcall",
                java.lang.invoke.MethodType.methodType(int.class, MemorySegment.class, long.class, int.class),
                FunctionDescriptor.of(JAVA_INT, ADDRESS, JAVA_LONG, JAVA_INT));
        try { return (int) regAddProposer.invoke(id, p, MemorySegment.ofAddress(h)) == 1; }
        catch (Throwable e) { throw failure(e); }
    }

    /** Assemble for validator me. Returns null on any fail-closed reject (unknown id, state mismatch, posture-forbidden engine). */
    public Chain assembleChain(byte[] genesis, int me, byte[] blsPub, byte[] blsSec) {
        try {
            MemorySegment h = (MemorySegment) chainAssemble.invoke(genesis, (long) genesis.length, me, blsPub, (long) blsPub.length, blsSec, (long) blsSec.length);
            return h.address() == 0 ? null : new Chain(h);
        } catch (Throwable e) { throw failure(e); }
    }

    /** What a record transaction does. */
    public enum RecordOp { PUT, TRANSFER, DELETE }
    /** A committed application record: owner, write count and bytes. */
    public record RecordEntry(byte[] owner, long version, byte[] value) {}
    /** A record read out of a verified state proof, with its key. */
    public record RecordLeaf(byte[] key, byte[] owner, long version, byte[] value) {
        RecordEntry entry() { return new RecordEntry(owner, version, value); }
    }
    static RecordLeaf decodeRecord(byte[] b, boolean withKey) {
        java.nio.ByteBuffer bb = java.nio.ByteBuffer.wrap(b);
        byte[] key = null;
        if (withKey) { key = new byte[32]; bb.get(key); }
        byte[] owner = new byte[32]; bb.get(owner);
        long version = bb.getLong();
        byte[] value = new byte[bb.getInt()]; bb.get(value);
        return new RecordLeaf(key, owner, version, value);
    }
    /** A signed, encoded record transaction from a 64 byte Ed25519 secret. */
    public byte[] signRecordTx(long chainId, long nonce, byte[] key, RecordOp op, byte[] value, byte[] secret) {
        return call(recordTxSign, chainId, nonce, key, (byte) op.ordinal(), value, (long) value.length, secret, (long) secret.length);
    }
    /** The 32 byte chain address of a public key. */
    public byte[] addressOf(byte[] publicKey) { return call(addressOfH, publicKey, (long) publicKey.length); }
    /** The record a verified state proof commits to. */
    public RecordLeaf recordFromProof(byte[] proof) { return decodeRecord(call(recordFromProofH, proof, (long) proof.length), true); }
    public boolean verifyStateProof(byte[] root, byte[] proof) {
        try { return (int) verifyProof.invoke(root, proof, (long) proof.length) == 1; }
        catch (Throwable t) { throw failure(t); }
    }

    public Node createNode(long chainId) {
        try {
            MemorySegment h = (MemorySegment) nodeNew.invoke(chainId);
            if (h.address() == 0) throw new IllegalStateException("node create failed");
            return new Node(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** Create a custodial key store protected by {@code passphrase} (unlocked). */
    public KeyStore createKeyStore(String passphrase) {
        try {
            MemorySegment h = (MemorySegment) ksNew.invoke(passphrase);
            if (h.address() == 0) throw new IllegalStateException("keystore create failed");
            return new KeyStore(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** Load a serialised key store. It comes back LOCKED - call unlock(). */
    public KeyStore loadKeyStore(byte[] blob) {
        try {
            MemorySegment h = (MemorySegment) ksLoad.invoke(blob, (long) blob.length);
            if (h.address() == 0) throw new IllegalStateException("keystore load failed");
            return new KeyStore(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** A custodial store that seals account signing secrets at rest. */
    public final class KeyStore implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment ks;
        private KeyStore(MemorySegment raw) { owner = new NativeHandle(raw, ksFree); ks = owner.pointer(); }

        /** Seal an account's secret; returns its 32-byte address. Requires unlocked. */
        public byte[] addAccount(byte[] pub, byte[] secret) {
            try (Arena call = Arena.ofConfined()) {
                MemorySegment out = call.allocate(32);
                int rc = (int) ksAdd.invoke(ks, pub, (long) pub.length, secret,
                                            (long) secret.length, out);
                if (rc != 0) throw new IllegalStateException("keystore add account failed (locked?)");
                return out.toArray(JAVA_BYTE);
            } catch (Throwable t) { throw failure(t); }
        }

        /** Decrypt the sealed secret for {@code address}. Requires unlocked. */
        public byte[] reveal(byte[] address) {
            try { return (byte[]) ksReveal.invoke(ks, address); }
            catch (Throwable t) { throw failure(t); }
        }

        /** The persistable (encrypted) blob - no plaintext key. */
        public byte[] serialise() {
            try { return (byte[]) ksSerialise.invoke(ks); }
            catch (Throwable t) { throw failure(t); }
        }

        /** Recover the master key from {@code passphrase}. Throws on a wrong passphrase. */
        public void unlock(String passphrase) {
            try {
                if ((int) ksUnlock.invoke(ks, passphrase) != 0) {
                    throw new IllegalStateException("keystore unlock failed");
                }
            } catch (Throwable t) { throw failure(t); }
        }

        /** Signs a transfer from the stored account at from without revealing its secret; the scheme follows the stored key and a zero fee gives the version 1 envelope. Returns the encoded transaction. */
        public byte[] signTransfer(long chainId, byte[] from, byte[] to, long amount, long nonce, long fee) {
            return call(ksSign, ks, chainId, from, to, amount, nonce, fee);
        }
        /** A record write signed by the stored account at from; the scheme follows the stored key. */
        public byte[] signRecord(long chainId, byte[] from, long nonce, byte[] key, RecordOp op, byte[] value) {
            return call(ksSignRecord, ks, chainId, from, nonce, key, (byte) op.ordinal(), value, (long) value.length);
        }
        /** The stored public key for address. */
        public byte[] publicKey(byte[] address) { return call(ksPublicKey, ks, address); }
        /** Whether the store holds address. */
        public boolean has(byte[] address) { try { return (int) ksHas.invoke(ks, address) == 1; } catch (Throwable t) { throw failure(t); } }
        /** Every stored address. */
        public byte[][] addresses() { return splitBlobList(invokeRes(ksAddresses, ks)); }
        /** Forgets the master key until the next unlock. */
        public void lock() { try { ksLock.invoke(ks); } catch (Throwable t) { throw failure(t); } }
        /** Whether secrets can currently be revealed. */
        public boolean unlocked() {
            try { return (int) ksUnlocked.invoke(ks) == 1; } catch (Throwable t) { throw failure(t); }
        }

        @Override public void close() { owner.close(); }
    }

    /** A running chain node. */
    public final class Node implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment node;
        private long eventHandle;
        private Node(MemorySegment raw) { owner = new NativeHandle(raw, nodeFree); node = owner.pointer(); }

        public Account newAccount() {
            byte[] secret = invokeRes(newAccount, node);
            byte[] pub = java.util.Arrays.copyOfRange(secret, 32, 64);
            return new Account(secret, pub, accountAddress(pub));
        }
        /** Fresh hybrid (Ed25519 + ML-DSA-65) post-quantum account. */
        public Account newAccountHybrid() {
            byte[] blob = invokeRes(newAccountHybrid, node);
            // [pub_len: 4 bytes big-endian][public][secret]
            int pl = ((blob[0] & 0xFF) << 24) | ((blob[1] & 0xFF) << 16) | ((blob[2] & 0xFF) << 8) | (blob[3] & 0xFF);
            byte[] pub = java.util.Arrays.copyOfRange(blob, 4, 4 + pl);
            byte[] sec = java.util.Arrays.copyOfRange(blob, 4 + pl, blob.length);
            return new Account(sec, pub, accountAddress(pub));
        }
        /** Build, sign, and admit a hybrid (post-quantum) transfer. */
        public byte[] submitTransferHybrid(byte[] secret, byte[] pub, byte[] to, long amount, long n) {
            try {
                return (byte[]) submitHybrid.invoke(node,
                    secret, (long) secret.length, pub, (long) pub.length, to, amount, n);
            } catch (Throwable t) { throw failure(t); }
        }
        public byte[] accountAddress(byte[] pub) {
            try { return (byte[]) addr.invoke(pub, (long) pub.length); }
            catch (Throwable t) { throw failure(t); }
        }
        // Valid until the first block is produced (reads do NOT seal genesis);
        // throws afterwards - never a silent no-op.
        public void credit(byte[] address, long amount) {
            int rc;
            try { rc = (int) credit.invoke(node, address, amount); }
            catch (Throwable t) { throw failure(t); }
            if (rc == 2) throw new IllegalStateException(
                "genesis is sealed (a block was produced); fund accounts with transfers");
            if (rc != 0) throw new RuntimeException("credit failed (status " + rc + ")");
        }
        public byte[] submitTransfer(byte[] secret, byte[] to, long amount, long n) {
            try { return (byte[]) submit.invoke(node, secret, (long) secret.length, to, amount, n); }
            catch (Throwable t) { throw failure(t); }
        }
        /** Ed25519 transfer carrying a priority-fee tip (version-2 envelope) for fee-market priority. */
        public byte[] submitTransferFee(byte[] secret, byte[] to, long amount, long n, long fee) {
            try { return (byte[]) submitFee.invoke(node, secret, (long) secret.length, to, amount, n, fee); }
            catch (Throwable t) { throw failure(t); }
        }
        public long produceBlock(long ts) {
            try (Arena call = Arena.ofConfined()) {
                MemorySegment out = call.allocate(JAVA_LONG);
                if ((int) produce.invoke(node, ts, out) != 0) throw new IllegalStateException("produce failed");
                return out.get(JAVA_LONG, 0);
            } catch (Throwable t) { throw failure(t); }
        }
        public long height()      { return u64(height); }
        public long mempoolSize() { return u64(mempool); }
        public long balance(byte[] a) { return u64a(balance, a); }
        public long nonce(byte[] a)   { return u64a(nonce, a); }
        /** The committed nonce advanced past every pending transfer from the address. */
        public long nextNonce(byte[] a) { return u64a(nodeNextNonce, a); }
        public byte[] stateRoot()  { return invokeRes(stateRoot, node); }
        public String drainEvents(){ return new String(invokeRes(drain, node), StandardCharsets.UTF_8); }
        public String metrics()    { return new String(invokeRes(metrics, node), StandardCharsets.UTF_8); }
        public byte[] proveAccount(byte[] a) {
            try { return (byte[]) prove.invoke(node, a); }
            catch (Throwable t) { throw failure(t); }
        }
        /** The whole chain as one blob: chain id, genesis credits and every finalized block with its certificate. Pending transactions are not included. */
        public byte[] snapshot() { return invokeRes(nodeSnapshot, node); }
        /** The encoded finalized block at height (1 based). */
        public byte[] blockAt(long height) { return call(nodeBlockAt, node, height); }
        /** Admits an already signed, encoded transaction; returns its txid. */
        public byte[] submitTx(byte[] encoded) { return call(nodeSubmitTx, node, encoded, (long) encoded.length); }
        /** Signs a transfer from the key store account at from and admits it; the secret never leaves the engine. */
        public byte[] submitTransferFromStore(KeyStore store, byte[] from, byte[] to, long amount, long nonce, long fee) {
            return call(nodeSubmitKs, node, store.ks, from, to, amount, nonce, fee);
        }
        /** Receives every chain event as one JSON object, synchronously from the node call that caused it; null removes the hook. While set, drainEvents is empty. */
        public void setEventHook(java.util.function.Consumer<String> hook) {
            try {
                if (eventHandle != 0) { NODE_EVENTS.remove(eventHandle); eventHandle = 0; }
                if (hook == null) { nodeSetEventHook.invoke(node, MemorySegment.NULL, MemorySegment.NULL); return; }
                eventHandle = NEXT_HANDLE.getAndIncrement();
                NODE_EVENTS.put(eventHandle, hook);
                nodeSetEventHook.invoke(node, nodeEventStub, MemorySegment.ofAddress(eventHandle));
            } catch (Throwable t) { throw failure(t); }
        }
        private long u64(NativeFunction mh) { try { return (long) mh.invoke(node); } catch (Throwable t) { throw failure(t); } }
        private long u64a(NativeFunction mh, byte[] a) { try { return (long) mh.invoke(node, a); } catch (Throwable t) { throw failure(t); } }
        @Override public void close() {
            if (!owner.isOpen()) return;
            if (eventHandle != 0) setEventHook(null);
            owner.close();
        }
    }

    // -- Persistence, networking and secure sessions --
    /** Rebuilds a node from Node#snapshot, replaying every block through consensus. Throws on a malformed blob. */
    public Node restoreNode(byte[] snapshot) { return restoreNode(snapshot, false); }
    /** Like restoreNode; with replay every archived block goes through consensus again (slow; audits the archive). */
    public Node restoreNode(byte[] snapshot, boolean replay) {
        try {
            MemorySegment h = (MemorySegment) (replay ? nodeRestoreReplay : nodeRestore).invoke(snapshot, (long) snapshot.length);
            if (h.address() == 0) throw new IllegalArgumentException("node restore refused (malformed snapshot)");
            return new Node(h);
        } catch (Throwable t) { throw failure(t); }
    }
    private static final java.util.Map<Long, java.util.function.Consumer<String>> NODE_EVENTS = new java.util.concurrent.ConcurrentHashMap<>();
    /** Points the native hook of handle h at hook (or clears it when null) and returns the new registry key, 0 when cleared. */
    private long hookEvents(NativeFunction setter, MemorySegment h, long previous, java.util.function.Consumer<String> hook) {
        try {
            if (previous != 0) NODE_EVENTS.remove(previous);
            if (hook == null) { if (previous != 0) setter.invoke(h, MemorySegment.NULL, MemorySegment.NULL); return 0; }
            long key = NEXT_HANDLE.getAndIncrement();
            NODE_EVENTS.put(key, hook);
            setter.invoke(h, nodeEventStub, MemorySegment.ofAddress(key));
            return key;
        } catch (Throwable t) { throw failure(t); }
    }
    @SuppressWarnings("unused")
    private static void nodeEventUpcall(MemorySegment ctx, MemorySegment json, long len) {
        var c = NODE_EVENTS.get(ctx.address());
        if (c == null) return;
        try { c.accept(new String(json.reinterpret(len).toArray(JAVA_BYTE), StandardCharsets.UTF_8)); } catch (Throwable e) { callbackFailed(e); }
    }
    private final MemorySegment nodeEventStub = upcall("nodeEventUpcall",
            java.lang.invoke.MethodType.methodType(void.class, MemorySegment.class, MemorySegment.class, long.class),
            FunctionDescriptor.ofVoid(ADDRESS, ADDRESS, JAVA_LONG));
    static byte[][] splitBlobList(byte[] b) {
        java.nio.ByteBuffer bb = java.nio.ByteBuffer.wrap(b);
        int n = bb.getInt(); byte[][] out = new byte[n][];
        for (int i = 0; i < n; i++) { byte[] it = new byte[bb.getInt()]; bb.get(it); out[i] = it; }
        return out;
    }

    /** The validator index that follows a chain without voting. */
    public static final int NET_OBSERVER = 0xFFFFFFFF;
    public static final int STEP_PROPOSE = 0, STEP_PREVOTE = 1, STEP_PRECOMMIT = 2;
    /** A gossip message to send to one peer. */
    public record Relay(int to, byte[] message) {}
    /** A consensus timer to arm; when it fires, call NetNode#onTimeout. */
    public record TimeoutRequest(int step, int round) {}
    /** What a NetNode wants done after an input: relays to send and timers to arm (durations are the caller's choice). */
    public record Outbound(java.util.List<Relay> relays, java.util.List<TimeoutRequest> timeouts) {}
    /** A long term peer identity: hybrid KEM pair and hybrid signature pair. */
    public record SecureIdentity(PortableAccount kem, PortableAccount sig) {}

    static Outbound decodeOutbound(byte[] b) {
        java.nio.ByteBuffer bb = java.nio.ByteBuffer.wrap(b);
        var relays = new java.util.ArrayList<Relay>(); var timeouts = new java.util.ArrayList<TimeoutRequest>();
        int rc = bb.getInt();
        for (int i = 0; i < rc; i++) { int to = bb.getInt(); byte[] m = new byte[bb.getInt()]; bb.get(m); relays.add(new Relay(to, m)); }
        int tc = bb.getInt();
        for (int i = 0; i < tc; i++) { int step = bb.get() & 0xFF; int round = bb.getInt(); timeouts.add(new TimeoutRequest(step, round)); }
        return new Outbound(relays, timeouts);
    }

    /** A validator or observer running BFT consensus over a gossip mesh with no socket and no clock of its own: every input returns an Outbound the application acts on. */
    public final class NetNode implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        private NetNode(MemorySegment raw) { owner = new NativeHandle(raw, netFree); h = owner.pointer(); }
        public void addPeer(int peer) { try { netAddPeer.invoke(h, peer); } catch (Throwable t) { throw failure(t); } }
        /** Encoded transactions this node proposes at the current height; cleared when it commits, so set the next height's list before advance. */
        public void setTransactions(byte[][] encodedTxs) {
            byte[] blob = blobList(encodedTxs);
            try { if ((int) netSetTxs.invoke(h, blob, (long) blob.length) != 1) throw new IllegalArgumentException("net node: malformed transaction"); }
            catch (Throwable t) { throw failure(t); }
        }
        public Outbound start() { return decodeOutbound(invokeRes(netStart, h)); }
        public Outbound onGossip(int from, byte[] payload) { return decodeOutbound(call(netOnGossip, h, from, payload, (long) payload.length)); }
        public Outbound onTimeout(TimeoutRequest t) { return decodeOutbound(call(netOnTimeout, h, (byte) t.step(), t.round())); }
        public Outbound advance() { return decodeOutbound(invokeRes(netAdvance, h)); }
        public boolean committed() { try { return (int) netCommitted.invoke(h) == 1; } catch (Throwable t) { throw failure(t); } }
        public long height() { try { return (long) netHeight.invoke(h); } catch (Throwable t) { throw failure(t); } }
        public boolean peerBanned(int peer) { try { return (int) netPeerBanned.invoke(h, peer) == 1; } catch (Throwable t) { throw failure(t); } }
        public byte[][] replayLog() { return splitBlobList(invokeRes(netReplayLog, h)); }
        public byte[] tip() { return invokeRes(netTip, h); }
        public byte[] stateRoot() { return invokeRes(netStateRoot, h); }
        public long balance(byte[] address) { try { return (long) netBalance.invoke(h, address); } catch (Throwable t) { throw failure(t); } }
        public byte[] proveAccount(byte[] address) { return call(netProve, h, address); }
        /** Record model networks: the committed record at key, or null. */
        public RecordEntry record(byte[] key) {
            try { return decodeRecord(call(netRecordH, h, key), false).entry(); }
            catch (RuntimeException e) { if (String.valueOf(e.getMessage()).contains("no such record")) return null; throw e; }
        }
        /** Record model networks: the next nonce an author must use. */
        public long recordNonce(byte[] address) { try { return (long) netRecordNonceH.invoke(h, address); } catch (Throwable t) { throw failure(t); } }
        /** Record model networks: a state inclusion proof for the record at key. */
        public byte[] proveRecord(byte[] key) { return call(netProveRecordH, h, key); }
        private long eventHandle;
        /** Buffered events (a block_finalized per committed height) as a JSON array; empty while a hook is set. */
        public String drainEvents() { return new String(invokeRes(netDrainEvents, h), StandardCharsets.UTF_8); }
        /** Receives every event as one JSON object, synchronously from the input that caused it; null removes the hook. */
        public void setEventHook(java.util.function.Consumer<String> hook) { eventHandle = hookEvents(netSetEventHook, h, eventHandle, hook); }
        /** Prometheus text: chain height, blocks finalized, gossip received, relayed and dropped, timeouts fired, peers banned. */
        public String metrics() { return new String(invokeRes(netMetrics, h), StandardCharsets.UTF_8); }
        @Override public void close() {
            if (!owner.isOpen()) return;
            eventHandle = hookEvents(netSetEventHook, h, eventHandle, null);
            owner.close();
        }
    }
    /** A consensus node for validator me of genesis, or an observer when me is NET_OBSERVER (bls key may then be null). */
    public NetNode newNetNode(byte[] genesis, int me, PortableAccount blsKey, long timestamp) {
        byte[] pk = blsKey == null ? new byte[0] : blsKey.publicKey(), sk = blsKey == null ? new byte[0] : blsKey.secret();
        try {
            MemorySegment h = (MemorySegment) netNew.invoke(genesis, (long) genesis.length, me, pk, (long) pk.length, sk, (long) sk.length, timestamp);
            if (h.address() == 0) throw new IllegalArgumentException("net node: malformed genesis or key");
            return new NetNode(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** A fresh long term identity. */
    /** A record write signed by a hybrid Ed25519 + ML-DSA-65 account (version 2 envelope). */
    public byte[] signRecordTxHybrid(long chainId, long nonce, byte[] key, RecordOp op, byte[] value, byte[] publicKey, byte[] secret) {
        return call(recordTxSignHybrid, chainId, nonce, key, (byte) op.ordinal(), value, (long) value.length,
                publicKey, (long) publicKey.length, secret, (long) secret.length);
    }
    /** An admission challenge: keep nonce, send wire. */
    public record AdmissionChallenge(byte[] nonce, byte[] wire) {}
    /** A peer record's fields. */
    public record PeerRecordInfo(int id, String host, int port, byte[] kemPublic, byte[] sigPublic, byte[] prekey, byte[] signature) {}
    /** A record for validator id at host:port signed with identity's hybrid signature key; prekey may be empty. */
    public byte[] signPeerRecord(int id, String host, int port, SecureIdentity identity, byte[] prekey) {
        byte[] kem = identity.kem().publicKey(), sp = identity.sig().publicKey(), ss = identity.sig().secret();
        return call(peerRecordSign, id, host, (short) port, kem, (long) kem.length, sp, (long) sp.length,
                prekey, (long) prekey.length, ss, (long) ss.length);
    }
    public boolean verifyPeerRecord(byte[] record) {
        try { return (int) peerRecordVerify.invoke(record, (long) record.length) == 1; } catch (Throwable t) { throw failure(t); }
    }
    public PeerRecordInfo readPeerRecord(byte[] record) {
        byte[][] f = splitBlobList(call(peerRecordFields, record, (long) record.length));
        return new PeerRecordInfo(java.nio.ByteBuffer.wrap(f[0]).getInt(), new String(f[1], StandardCharsets.UTF_8),
                java.nio.ByteBuffer.wrap(f[2]).getShort() & 0xFFFF, f[3], f[4], f[5], f[6]);
    }
    /** An empty address book. */
    public AddressBook newAddressBook() { return new AddressBook((MemorySegment) invokeNoArg(bookNew)); }
    /** A book decoded from its canonical encoding; records are verified only when merged. */
    public AddressBook decodeAddressBook(byte[] encoded) {
        try {
            MemorySegment b = (MemorySegment) bookDecode.invoke(encoded, (long) encoded.length);
            if (b.address() == 0) throw new IllegalArgumentException("address book: malformed encoding");
            return new AddressBook(b);
        } catch (Throwable t) { throw failure(t); }
    }
    private Object invokeNoArg(NativeFunction mh) { try { return mh.invoke(); } catch (Throwable t) { throw failure(t); } }
    /** The peer records a node knows. add is the trusted local path; merge verifies every record and never overwrites a known id. */
    public final class AddressBook implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        private AddressBook(MemorySegment raw) { owner = new NativeHandle(raw, bookFree); h = owner.pointer(); }
        public void add(byte[] record) {
            try { if ((int) bookAdd.invoke(h, record, (long) record.length) != 0) throw new IllegalArgumentException("address book: malformed record"); }
            catch (Throwable t) { throw failure(t); }
        }
        /** Learns the verified records of an encoded book that are not yet known; returns how many were added. */
        public int merge(byte[] encoded) {
            try {
                long n = (long) bookMerge.invoke(h, encoded, (long) encoded.length);
                if (n < 0) throw new IllegalArgumentException("address book: malformed book");
                return (int) n;
            } catch (Throwable t) { throw failure(t); }
        }
        public byte[] record(int id) { return contains(id) ? call(bookGet, h, id) : null; }
        public boolean contains(int id) { try { return (int) bookContains.invoke(h, id) == 1; } catch (Throwable t) { throw failure(t); } }
        public long size() { try { return (long) bookSize.invoke(h); } catch (Throwable t) { throw failure(t); } }
        public byte[][] records() { return splitBlobList(invokeRes(bookRecords, h)); }
        public byte[] encode() { return invokeRes(bookEncode, h); }
        @Override public void close() { owner.close(); }
    }
    /** A Noise identity: the X25519 static pair and the hybrid signature pair. */
    public record NoiseIdentity(PortableAccount noiseStatic, PortableAccount sig) {}
    public NoiseIdentity generateNoiseIdentity() {
        byte[][] p = splitBlobList(invokePtrRes(noiseIdentity));
        return new NoiseIdentity(new PortableAccount(p[0], p[1]), new PortableAccount(p[2], p[3]));
    }
    private byte[] noiseBlob(NoiseIdentity me) {
        return blobList(new byte[][]{me.noiseStatic().publicKey(), me.noiseStatic().secret(), me.sig().publicKey(), me.sig().secret()});
    }
    /** The dialing side of a Noise link: its handshakeMessage is msg0. */
    public NoiseSession initiateNoiseSession(NoiseIdentity me, byte[] prologue) {
        byte[] id = noiseBlob(me);
        try { return NoiseSession.of(this, (MemorySegment) noiseInitiate.invoke(id, (long) id.length, prologue, (long) prologue.length)); }
        catch (Throwable t) { throw failure(t); }
    }
    /** The accepting side, from msg0: its handshakeMessage is msg1. */
    public NoiseSession acceptNoiseSession(NoiseIdentity me, byte[] msg0, byte[] prologue) {
        byte[] id = noiseBlob(me);
        try { return NoiseSession.of(this, (MemorySegment) noiseAccept.invoke(id, (long) id.length, msg0, (long) msg0.length, prologue, (long) prologue.length)); }
        catch (Throwable t) { throw failure(t); }
    }
    /** A Noise XX link with a post quantum identity proof; confidentiality is X25519. Pin peerIdentity. */
    public static final class NoiseSession implements AutoCloseable {
        private final Aviary bc;
        private final NativeHandle owner;
        private final MemorySegment h;
        private NoiseSession(Aviary bc, MemorySegment raw) { this.bc = bc; owner = new NativeHandle(raw, bc.noiseFree); h = owner.pointer(); }
        static NoiseSession of(Aviary bc, MemorySegment h) {
            if (h.address() == 0) throw new IllegalArgumentException("noise: session refused");
            return new NoiseSession(bc, h);
        }
        private void check(NativeFunction mh, byte[] in, String what) {
            try { if ((int) mh.invoke(h, in, (long) in.length) != 0) throw new IllegalArgumentException("noise: " + what); }
            catch (Throwable t) { throw failure(t); }
        }
        public byte[] handshakeMessage() { return bc.invokeRes(bc.noiseMessage, h); }
        public byte[] completeInitiator(byte[] msg1) { return bc.call(bc.noiseCompleteInit, h, msg1, (long) msg1.length); }
        public void completeResponder(byte[] msg2) { check(bc.noiseCompleteResp, msg2, "handshake refused"); }
        public byte[] identityProof() { return bc.invokeRes(bc.noiseProof, h); }
        public void verifyIdentityProof(byte[] proof) { check(bc.noiseVerifyProof, proof, "identity proof refused"); }
        public boolean open() { try { return (int) bc.noiseOpen.invoke(h) == 1; } catch (Throwable t) { throw failure(t); } }
        public byte[] peerIdentity() { return bc.invokeRes(bc.noisePeerIdentity, h); }
        public byte[] peerStatic() { return bc.invokeRes(bc.noisePeerStatic, h); }
        public byte[] handshakeHash() { return bc.invokeRes(bc.noiseHash, h); }
        public byte[] encrypt(byte[] plaintext) { return bc.call(bc.noiseEncrypt, h, plaintext, (long) plaintext.length); }
        public byte[] decrypt(byte[] record) { return bc.call(bc.noiseDecrypt, h, record, (long) record.length); }
        @Override public void close() { owner.close(); }
    }
    /**
     * A deterministic in-memory mesh of NetNodes for tests, simulations and single process networks.
     * Relays go in emission order; a timeout fires only when none is pending, earliest round and step first.
     * A node's index is its mesh id and must match the me it was created with.
     */
    public static final class PeerMesh implements AutoCloseable {
        public final java.util.List<NetNode> nodes;
        private final java.util.ArrayDeque<Object[]> queue = new java.util.ArrayDeque<>();
        private final java.util.List<int[]> timeouts = new java.util.ArrayList<>();
        public PeerMesh(java.util.List<NetNode> nodes) { this.nodes = new java.util.ArrayList<>(nodes); }
        public void link(int a, int b) { nodes.get(a).addPeer(b); nodes.get(b).addPeer(a); }
        public void linkAll() { for (int a = 0; a < nodes.size(); a++) for (int b = a + 1; b < nodes.size(); b++) link(a, b); }
        public void apply(int node, Outbound o) {
            for (Relay r : o.relays()) queue.add(new Object[]{node, r.to(), r.message()});
            for (TimeoutRequest t : o.timeouts()) timeouts.add(new int[]{t.round(), t.step(), node});
        }
        public void start() { for (int i = 0; i < nodes.size(); i++) apply(i, nodes.get(i).start()); }
        public void advance() { for (int i = 0; i < nodes.size(); i++) apply(i, nodes.get(i).advance()); }
        /** Delivers the next relay; false when none is pending. */
        public boolean deliver() {
            Object[] m = queue.poll();
            if (m == null) return false;
            int to = (int) m[1];
            apply(to, nodes.get(to).onGossip((int) m[0], (byte[]) m[2]));
            return true;
        }
        /** Delivers one relay, or fires the earliest armed timeout when none is pending. */
        public boolean step() {
            if (deliver()) return true;
            if (timeouts.isEmpty()) return false;
            timeouts.sort((p, q) -> p[0] != q[0] ? Integer.compare(p[0], q[0]) : p[1] != q[1] ? Integer.compare(p[1], q[1]) : Integer.compare(p[2], q[2]));
            int[] t = timeouts.remove(0);
            apply(t[2], nodes.get(t[2]).onTimeout(new TimeoutRequest(t[1], t[0])));
            return true;
        }
        /** Steps until until holds or budget steps passed; returns whether it held. */
        public boolean run(java.util.function.BooleanSupplier until, int budget) {
            for (int i = 0; i < budget && !until.getAsBoolean(); i++) if (!step()) break;
            return until.getAsBoolean();
        }
        /** Runs until the given validators (all when none) committed, then drains the relays; armed timeouts are left alone. */
        public boolean settle(int... validators) {
            int[] v = validators.length == 0 ? java.util.stream.IntStream.range(0, nodes.size()).toArray() : validators;
            boolean ok = run(() -> java.util.Arrays.stream(v).allMatch(i -> nodes.get(i).committed()), 20000);
            while (deliver()) { }
            return ok;
        }
        @Override public void close() { nodes.forEach(NetNode::close); }
    }
    public SecureIdentity generateSecureIdentity() {
        byte[][] p = splitBlobList(invokePtrRes(secIdentity));
        return new SecureIdentity(new PortableAccount(p[0], p[1]), new PortableAccount(p[2], p[3]));
    }
    private byte[] invokePtrRes(NativeFunction mh) { try { return (byte[]) mh.invoke(); } catch (Throwable t) { throw failure(t); } }
    /** A confidential, mutually authenticated, post quantum hybrid link. Pin peerIdentity against the key you expect. */
    public final class SecureSession implements AutoCloseable {
        private final NativeHandle owner;
        private final MemorySegment h;
        private SecureSession(MemorySegment raw) { owner = new NativeHandle(raw, secFree); h = owner.pointer(); }
        /** The handshake message this side must send: the first message for an initiator, the reply for a responder. */
        public byte[] handshakeMessage() { return invokeRes(secHandshake, h); }
        /** Initiator only: consumes the responder's reply. Throws when the responder does not verify. */
        public void complete(byte[] reply) {
            try { if ((int) secComplete.invoke(h, reply, (long) reply.length) != 1) throw new IllegalArgumentException("secure session: responder refused"); }
            catch (Throwable t) { throw failure(t); }
        }
        public boolean open() { try { return (int) secOpen.invoke(h) == 1; } catch (Throwable t) { throw failure(t); } }
        public byte[] peerIdentity() { return invokeRes(secPeer, h); }
        public byte[] encrypt(byte[] plaintext) { return call(secEncrypt, h, plaintext, (long) plaintext.length); }
        public byte[] decrypt(byte[] frame) { return call(secDecrypt, h, frame, (long) frame.length); }
        @Override public void close() { owner.close(); }
    }
    /** Dialing side: encapsulates to the responder's KEM public key and authenticates with sig. */
    public SecureSession initiateSecureSession(byte[] responderKemPublic, PortableAccount sig) {
        try {
            MemorySegment h = (MemorySegment) secInitiate.invoke(responderKemPublic, (long) responderKemPublic.length,
                    sig.publicKey(), (long) sig.publicKey().length, sig.secret(), (long) sig.secret().length);
            if (h.address() == 0) throw new IllegalArgumentException("secure session: initiate failed");
            return new SecureSession(h);
        } catch (Throwable t) { throw failure(t); }
    }
    /** Accepting side: consumes the initiator's first message under me; open at once. */
    public SecureSession acceptSecureSession(SecureIdentity me, byte[] firstMessage) {
        try {
            MemorySegment h = (MemorySegment) secAccept.invoke(
                    me.kem().publicKey(), (long) me.kem().publicKey().length, me.kem().secret(), (long) me.kem().secret().length,
                    me.sig().publicKey(), (long) me.sig().publicKey().length, me.sig().secret(), (long) me.sig().secret().length,
                    firstMessage, (long) firstMessage.length);
            if (h.address() == 0) throw new IllegalArgumentException("secure session: initiator refused");
            return new SecureSession(h);
        } catch (Throwable t) { throw failure(t); }
    }

    // -- FFM plumbing ---------------------------------------------------------
    private NativeFunction h(String name, FunctionDescriptor type) {
        return new NativeFunction(linker, lib, releases, name, type);
    }
    /** What a failed call throws: the engine's own exception when there is one, never wrapped in another. */
    private static RuntimeException failure(Throwable t) {
        if (t instanceof Error e) throw e;
        return t instanceof RuntimeException e ? e : new IllegalStateException(t);
    }
    private MemorySegment invokePtr(NativeFunction mh) { try { return (MemorySegment) mh.invoke(); } catch (Throwable t) { throw failure(t); } }
    private byte[] invokeRes(NativeFunction mh, MemorySegment node) { return call(mh, node); }
    private byte[] call1(NativeFunction mh, byte[] in) { return call(mh, in); }
    private String cstr(MemorySegment p) { return p.reinterpret(Long.MAX_VALUE).getString(0); }

    /** Nothing is held per instance: every node, chain and session is closed on
     *  its own, and the engine stays loaded for the life of the process, since
     *  threads that called into it run its cleanup when they end. */
    @Override public void close() {}
}
