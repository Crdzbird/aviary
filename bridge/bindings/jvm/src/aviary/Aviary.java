package aviary;

import java.nio.charset.StandardCharsets;

import static aviary.NativeType.*;

/**
 * Aviary for the JVM and Android. Drives the full node - create a chain,
 * accounts, transfer, produce blocks, stream events, metrics, light-client
 * verification - plus EVM/Bitcoin/Solana interop, over the C ABI. Usable from
 * Java and Kotlin alike.
 */
public final class Aviary implements AutoCloseable {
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
        init       = new NativeFunction("aviary_init", INT);
        version    = new NativeFunction("aviary_version", TEXT);
        backend    = new NativeFunction("aviary_crypto_backend_version", TEXT);
        nodeNew    = new NativeFunction("aviary_node_new", ADDRESS, LONG);
        nodeFree   = new NativeFunction("aviary_node_free", VOID, ADDRESS);
        newAccount = new NativeFunction("aviary_node_new_account", BUFFER, ADDRESS);
        addr       = new NativeFunction("aviary_account_address", BUFFER, ADDRESS, LONG);
        credit     = new NativeFunction("aviary_node_credit", INT, ADDRESS, ADDRESS, LONG);
        submit     = new NativeFunction("aviary_node_submit_transfer", BUFFER, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, LONG);
        submitFee  = new NativeFunction("aviary_node_submit_transfer_fee", BUFFER, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, LONG, LONG);
        newAccountHybrid = new NativeFunction("aviary_node_new_account_hybrid", BUFFER, ADDRESS);
        submitHybrid = new NativeFunction("aviary_node_submit_transfer_hybrid", BUFFER, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, LONG);
        produce    = new NativeFunction("aviary_node_produce_block", INT, ADDRESS, LONG, ADDRESS);
        height     = new NativeFunction("aviary_node_height", LONG, ADDRESS);
        balance    = new NativeFunction("aviary_node_balance", LONG, ADDRESS, ADDRESS);
        nonce      = new NativeFunction("aviary_node_nonce", LONG, ADDRESS, ADDRESS);
        mempool    = new NativeFunction("aviary_node_mempool_size", LONG, ADDRESS);
        stateRoot  = new NativeFunction("aviary_node_state_root", BUFFER, ADDRESS);
        drain      = new NativeFunction("aviary_node_drain_events", BUFFER, ADDRESS);
        metrics    = new NativeFunction("aviary_node_metrics", BUFFER, ADDRESS);
        prove      = new NativeFunction("aviary_node_prove_account", BUFFER, ADDRESS, ADDRESS);
        verifyProof= new NativeFunction("aviary_verify_state_proof", INT, ADDRESS, ADDRESS, LONG);
        ethAddr    = new NativeFunction("aviary_eth_address", BUFFER, ADDRESS);
        btcAddr    = new NativeFunction("aviary_btc_address", BUFFER, ADDRESS);
        solAddr    = new NativeFunction("aviary_sol_address", BUFFER, ADDRESS);
        ksNew      = new NativeFunction("aviary_keystore_new", ADDRESS, ADDRESS);
        ksAdd      = new NativeFunction("aviary_keystore_add_account", INT, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, ADDRESS);
        ksReveal   = new NativeFunction("aviary_keystore_reveal", BUFFER, ADDRESS, ADDRESS);
        ksSerialise= new NativeFunction("aviary_keystore_serialise", BUFFER, ADDRESS);
        ksLoad     = new NativeFunction("aviary_keystore_load", ADDRESS, ADDRESS, LONG);
        ksUnlock   = new NativeFunction("aviary_keystore_unlock", INT, ADDRESS, ADDRESS);
        ksUnlocked = new NativeFunction("aviary_keystore_unlocked", INT, ADDRESS);
        ksFree     = new NativeFunction("aviary_keystore_free", VOID, ADDRESS);
        kemKeygen  = new NativeFunction("aviary_hybrid_kem_keygen", BUFFER);
        pSealPass  = new NativeFunction("aviary_portable_seal_passphrase", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, LONG);
        pOpenPass  = new NativeFunction("aviary_portable_open_passphrase", BUFFER, ADDRESS, LONG, ADDRESS);
        pSealTo    = new NativeFunction("aviary_portable_seal_to", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        pOpenTo    = new NativeFunction("aviary_portable_open_to", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        pSealSigned= new NativeFunction("aviary_portable_seal_signed_to", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        pOpenSigned= new NativeFunction("aviary_portable_open_signed_from", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        thCreate   = new NativeFunction("aviary_threshold_create", BUFFER, SHORT, SHORT);
        thInfo     = new NativeFunction("aviary_threshold_share_info", BUFFER, ADDRESS, LONG);
        thSeal     = new NativeFunction("aviary_threshold_share_seal", BUFFER, ADDRESS, LONG, ADDRESS, LONG, LONG);
        thUnseal   = new NativeFunction("aviary_threshold_share_unseal", BUFFER, ADDRESS, LONG, ADDRESS);
        thCommit   = new NativeFunction("aviary_threshold_commit", BUFFER, ADDRESS, LONG);
        thCerNew   = new NativeFunction("aviary_threshold_ceremony_new", ADDRESS, ADDRESS, ADDRESS, LONG, ADDRESS, LONG);
        thCerFree  = new NativeFunction("aviary_threshold_ceremony_free", VOID, ADDRESS);
        thSign     = new NativeFunction("aviary_threshold_sign", BUFFER, ADDRESS, ADDRESS, LONG, ADDRESS);
        thVerify   = new NativeFunction("aviary_threshold_verify_share", INT, ADDRESS, SHORT, ADDRESS, ADDRESS);
        thAgg      = new NativeFunction("aviary_threshold_aggregate", BUFFER, ADDRESS, ADDRESS, ADDRESS, LONG);
        asDescribe = new NativeFunction("aviary_assurance_describe", BUFFER, SHORT);
        txEncode   = new NativeFunction("aviary_tx_encode", BUFFER, BYTE, LONG, BYTE, LONG, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        smSeal     = new NativeFunction("aviary_sealed_tx_seal", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        smNew      = new NativeFunction("aviary_sealed_mempool_new", ADDRESS, LONG);
        smAdd      = new NativeFunction("aviary_sealed_mempool_add", INT, ADDRESS, ADDRESS, LONG);
        smSize     = new NativeFunction("aviary_sealed_mempool_size", LONG, ADDRESS);
        smReveal   = new NativeFunction("aviary_sealed_mempool_reveal", BUFFER, ADDRESS, ADDRESS, LONG, LONG);
        smFree     = new NativeFunction("aviary_sealed_mempool_free", VOID, ADDRESS);
        bbsKeygen  = new NativeFunction("aviary_bbs_keygen", BUFFER, ADDRESS, LONG);
        credPolicyEncode = new NativeFunction("aviary_credential_policy_encode", BUFFER, LONG, ADDRESS, LONG, ADDRESS, LONG, INT, BYTE);
        credPolicyHash = new NativeFunction("aviary_credential_policy_hash", BUFFER, ADDRESS, LONG);
        credIssue  = new NativeFunction("aviary_credential_issue", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, BYTE, LONG, INT);
        credPresent = new NativeFunction("aviary_credential_present", BUFFER, ADDRESS, LONG, ADDRESS, LONG, INT, ADDRESS, ADDRESS, LONG);
        credGateNew = new NativeFunction("aviary_credential_gate_new", ADDRESS, ADDRESS, LONG);
        credGateRevoke = new NativeFunction("aviary_credential_gate_revoke_epoch", VOID, ADDRESS, INT);
        credGateAdmit = new NativeFunction("aviary_credential_gate_admit", INT, ADDRESS, INT, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, LONG);
        credGateFree = new NativeFunction("aviary_credential_gate_free", VOID, ADDRESS);
        credPolicyEncodeEx = new NativeFunction("aviary_credential_policy_encode_ex", BUFFER, LONG, ADDRESS, LONG, ADDRESS, LONG, INT, BYTE, BYTE);
        membershipCommit = new NativeFunction("aviary_membership_commit", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        blindIssue = new NativeFunction("aviary_blind_issue", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, BYTE, LONG, INT);
        finalizeMembership = new NativeFunction("aviary_finalize_membership", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        credPresentPseud = new NativeFunction("aviary_credential_present_pseudonymous", BUFFER, ADDRESS, LONG, ADDRESS, LONG, INT, ADDRESS, ADDRESS, LONG);
        credGateAdmitPseud = new NativeFunction("aviary_credential_gate_admit_pseudonymous", BUFFER, ADDRESS, INT, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, LONG);
        credGateRevokeNym = new NativeFunction("aviary_credential_gate_revoke_nym", VOID, ADDRESS, ADDRESS, LONG);
        credGateNoteAdmission = new NativeFunction("aviary_credential_gate_note_admission", INT, ADDRESS, INT, ADDRESS, ADDRESS, LONG);
        blsKeygen  = new NativeFunction("aviary_bls_keygen", BUFFER, ADDRESS, LONG);
        bpEncode   = new NativeFunction("aviary_blueprint_encode", BUFFER, ADDRESS, ADDRESS, ADDRESS, ADDRESS, LONG);
        bpHash     = new NativeFunction("aviary_blueprint_hash", BUFFER, ADDRESS, LONG);
        registryIds = new NativeFunction("aviary_registry_ids", BUFFER, BYTE);
        genesisBuild = new NativeFunction("aviary_genesis_build", BUFFER, LONG, LONG, SHORT, BYTE, ADDRESS, ADDRESS, LONG, ADDRESS, ADDRESS, LONG);
        genesisCommitBp = new NativeFunction("aviary_genesis_commit_blueprint", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        genesisHash = new NativeFunction("aviary_genesis_hash", BUFFER, ADDRESS, LONG);
        chainAssemble = new NativeFunction("aviary_chain_assemble", ADDRESS, ADDRESS, LONG, INT, ADDRESS, LONG, ADDRESS, LONG);
        chainHeight = new NativeFunction("aviary_chain_height", LONG, ADDRESS);
        chainBlueprint = new NativeFunction("aviary_chain_blueprint", BUFFER, ADDRESS);
        chainPropose = new NativeFunction("aviary_chain_propose", BUFFER, ADDRESS, LONG);
        chainSeal  = new NativeFunction("aviary_chain_seal", BUFFER, ADDRESS, ADDRESS, LONG);
        chainMine  = new NativeFunction("aviary_chain_mine", BUFFER, ADDRESS, ADDRESS, LONG);
        chainSubmit = new NativeFunction("aviary_chain_submit", INT, ADDRESS, ADDRESS, LONG, ADDRESS, LONG);
        chainFree  = new NativeFunction("aviary_chain_free", VOID, ADDRESS);
        chainDrainEvents = new NativeFunction("aviary_chain_drain_events", BUFFER, ADDRESS);
        chainSetEventHook = new NativeFunction("aviary_chain_set_event_hook", VOID, ADDRESS, ADDRESS, ADDRESS);
        chainMetrics = new NativeFunction("aviary_chain_metrics", BUFFER, ADDRESS);
        chainChainId = new NativeFunction("aviary_chain_chain_id", LONG, ADDRESS);
        ksSignRecord = new NativeFunction("aviary_keystore_sign_record", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, BYTE, ADDRESS, LONG);
        recordTxSignHybrid = new NativeFunction("aviary_record_tx_sign_hybrid", BUFFER, LONG, LONG, ADDRESS, BYTE, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        peerRecordSign = new NativeFunction("aviary_peer_record_sign", BUFFER, INT, ADDRESS, SHORT, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        peerRecordVerify = new NativeFunction("aviary_peer_record_verify", INT, ADDRESS, LONG);
        peerRecordFields = new NativeFunction("aviary_peer_record_fields", BUFFER, ADDRESS, LONG);
        bookNew = new NativeFunction("aviary_address_book_new", ADDRESS);
        bookDecode = new NativeFunction("aviary_address_book_decode", ADDRESS, ADDRESS, LONG);
        bookEncode = new NativeFunction("aviary_address_book_encode", BUFFER, ADDRESS);
        bookAdd = new NativeFunction("aviary_address_book_add", INT, ADDRESS, ADDRESS, LONG);
        bookMerge = new NativeFunction("aviary_address_book_merge", LONG, ADDRESS, ADDRESS, LONG);
        bookGet = new NativeFunction("aviary_address_book_get", BUFFER, ADDRESS, INT);
        bookContains = new NativeFunction("aviary_address_book_contains", INT, ADDRESS, INT);
        bookSize = new NativeFunction("aviary_address_book_size", LONG, ADDRESS);
        bookRecords = new NativeFunction("aviary_address_book_records", BUFFER, ADDRESS);
        bookFree = new NativeFunction("aviary_address_book_free", VOID, ADDRESS);
        noiseIdentity = new NativeFunction("aviary_noise_identity_generate", BUFFER);
        noiseInitiate = new NativeFunction("aviary_noise_initiate", ADDRESS, ADDRESS, LONG, ADDRESS, LONG);
        noiseAccept = new NativeFunction("aviary_noise_accept", ADDRESS, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        noiseMessage = new NativeFunction("aviary_noise_handshake_message", BUFFER, ADDRESS);
        noiseCompleteInit = new NativeFunction("aviary_noise_complete_initiator", BUFFER, ADDRESS, ADDRESS, LONG);
        noiseCompleteResp = new NativeFunction("aviary_noise_complete_responder", INT, ADDRESS, ADDRESS, LONG);
        noiseProof = new NativeFunction("aviary_noise_identity_proof", BUFFER, ADDRESS);
        noiseVerifyProof = new NativeFunction("aviary_noise_verify_identity_proof", INT, ADDRESS, ADDRESS, LONG);
        noiseOpen = new NativeFunction("aviary_noise_open", INT, ADDRESS);
        noisePeerIdentity = new NativeFunction("aviary_noise_peer_identity", BUFFER, ADDRESS);
        noisePeerStatic = new NativeFunction("aviary_noise_peer_static", BUFFER, ADDRESS);
        noiseHash = new NativeFunction("aviary_noise_handshake_hash", BUFFER, ADDRESS);
        noiseEncrypt = new NativeFunction("aviary_noise_encrypt", BUFFER, ADDRESS, ADDRESS, LONG);
        noiseDecrypt = new NativeFunction("aviary_noise_decrypt", BUFFER, ADDRESS, ADDRESS, LONG);
        noiseFree = new NativeFunction("aviary_noise_free", VOID, ADDRESS);
        admChallenge = new NativeFunction("aviary_admission_challenge", BUFFER, INT);
        admAnswer = new NativeFunction("aviary_admission_answer", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        admGranted = new NativeFunction("aviary_admission_granted", INT, ADDRESS, INT, ADDRESS, LONG, ADDRESS, LONG, LONG);
        chainStateRoot = new NativeFunction("aviary_chain_state_root", BUFFER, ADDRESS);
        chainAddTx = new NativeFunction("aviary_chain_add_tx", BUFFER, ADDRESS, ADDRESS, LONG);
        chainPendingCount = new NativeFunction("aviary_chain_pending_count", LONG, ADDRESS);
        chainRecord = new NativeFunction("aviary_chain_record", BUFFER, ADDRESS, ADDRESS);
        chainRecordNonce = new NativeFunction("aviary_chain_record_nonce", LONG, ADDRESS, ADDRESS);
        chainProveRecord = new NativeFunction("aviary_chain_prove_record", BUFFER, ADDRESS, ADDRESS);
        recordTxSign = new NativeFunction("aviary_record_tx_sign", BUFFER, LONG, LONG, ADDRESS, BYTE, ADDRESS, LONG, ADDRESS, LONG);
        recordFromProofH = new NativeFunction("aviary_record_from_proof", BUFFER, ADDRESS, LONG);
        addressOfH = new NativeFunction("aviary_address_of", BUFFER, ADDRESS, LONG);
        regAddEngine = new NativeFunction("aviary_registry_add_engine", INT, ADDRESS, ADDRESS, ADDRESS, ADDRESS, INT);
        regAddProposer = new NativeFunction("aviary_registry_add_proposer", INT, ADDRESS, ADDRESS, ADDRESS);
        genesisHeaderH = new NativeFunction("aviary_genesis_header", BUFFER, ADDRESS, LONG);
        childRegEncode = new NativeFunction("aviary_child_registration_encode", BUFFER, LONG, ADDRESS, LONG, ADDRESS, ADDRESS, LONG, BYTE);
        subchainPolicyEncode = new NativeFunction("aviary_subchain_policy_encode", BUFFER, SHORT, BYTE, SHORT, SHORT, ADDRESS, LONG);
        genesisCommitSubchains = new NativeFunction("aviary_genesis_commit_subchain_policy", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        genesisCommitBinding = new NativeFunction("aviary_genesis_commit_parent_binding", BUFFER, ADDRESS, LONG, LONG, ADDRESS);
        blockHeaderH = new NativeFunction("aviary_block_header", BUFFER, ADDRESS, LONG);
        headerSubchainRootH = new NativeFunction("aviary_header_subchain_root", BUFFER, ADDRESS, LONG);
        certifiedHeaderEncode = new NativeFunction("aviary_certified_header_encode", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        anchorEncode = new NativeFunction("aviary_anchor_encode", BUFFER, LONG, ADDRESS, LONG);
        chainProposeAnchored = new NativeFunction("aviary_chain_propose_anchored", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        chainCertify = new NativeFunction("aviary_chain_certify", BUFFER, ADDRESS, ADDRESS, LONG);
        chainChildTip = new NativeFunction("aviary_chain_child_tip", BUFFER, ADDRESS, LONG);
        chainSubchainHop = new NativeFunction("aviary_chain_subchain_hop", BUFFER, ADDRESS, LONG);
        chainProveAccount = new NativeFunction("aviary_chain_prove_account", BUFFER, ADDRESS, ADDRESS);
        subchainProofEncode = new NativeFunction("aviary_subchain_proof_encode", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        subchainProofVerify = new NativeFunction("aviary_subchain_proof_verify", INT, ADDRESS, ADDRESS, LONG);
        chainScheduleValidators = new NativeFunction("aviary_chain_schedule_validators", INT, ADDRESS, ADDRESS, ADDRESS, LONG);
        chainValidatorsH = new NativeFunction("aviary_chain_validators", BUFFER, ADDRESS);
        lcNew = new NativeFunction("aviary_light_client_new", ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        lcAccept = new NativeFunction("aviary_light_client_accept", INT, ADDRESS, ADDRESS, LONG, ADDRESS, LONG);
        lcAcceptSkipping = new NativeFunction("aviary_light_client_accept_skipping", INT, ADDRESS, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        lcHeight = new NativeFunction("aviary_light_client_height", LONG, ADDRESS);
        lcTip = new NativeFunction("aviary_light_client_tip", BUFFER, ADDRESS);
        lcValidators = new NativeFunction("aviary_light_client_validators", BUFFER, ADDRESS);
        lcSetTrust = new NativeFunction("aviary_light_client_set_trust_level", VOID, ADDRESS, INT, INT);
        lcSetMaxSkip = new NativeFunction("aviary_light_client_set_max_skip", VOID, ADDRESS, LONG);
        lcFree = new NativeFunction("aviary_light_client_free", VOID, ADDRESS);
        treeNodeEncode = new NativeFunction("aviary_chain_tree_node_encode", BUFFER, LONG, ADDRESS, LONG, SHORT, ADDRESS, ADDRESS, LONG, ADDRESS, ADDRESS, ADDRESS, LONG, SHORT, SHORT, ADDRESS, LONG);
        treeSpecError = new NativeFunction("aviary_chain_tree_spec_error", BUFFER, ADDRESS, LONG);
        treeBuild = new NativeFunction("aviary_chain_tree_build", ADDRESS, ADDRESS, LONG);
        treeChainIds = new NativeFunction("aviary_chain_tree_chain_ids", BUFFER, ADDRESS);
        treeHeight = new NativeFunction("aviary_chain_tree_height", LONG, ADDRESS, LONG);
        treeGenesis = new NativeFunction("aviary_chain_tree_genesis", BUFFER, ADDRESS, LONG);
        treeTip = new NativeFunction("aviary_chain_tree_tip", BUFFER, ADDRESS, LONG);
        treePending = new NativeFunction("aviary_chain_tree_pending_anchors", INT, ADDRESS, LONG);
        treeProduce = new NativeFunction("aviary_chain_tree_produce", BUFFER, ADDRESS, LONG, LONG);
        treeProve = new NativeFunction("aviary_chain_tree_prove_account", BUFFER, ADDRESS, LONG, ADDRESS);
        treeVerify = new NativeFunction("aviary_chain_tree_verify", INT, ADDRESS, ADDRESS, LONG);
        treeSetTxSource = new NativeFunction("aviary_chain_tree_set_tx_source", VOID, ADDRESS, ADDRESS, ADDRESS);
        treeSetFinalized = new NativeFunction("aviary_chain_tree_set_finalized_hook", VOID, ADDRESS, ADDRESS, ADDRESS);
        treeFree = new NativeFunction("aviary_chain_tree_free", VOID, ADDRESS);
        nodeSetEventHook = new NativeFunction("aviary_node_set_event_hook", VOID, ADDRESS, ADDRESS, ADDRESS);
        nodeSnapshot = new NativeFunction("aviary_node_snapshot", BUFFER, ADDRESS);
        nodeRestore = new NativeFunction("aviary_node_restore", ADDRESS, ADDRESS, LONG);
        nodeRestoreReplay = new NativeFunction("aviary_node_restore_replay", ADDRESS, ADDRESS, LONG);
        nodeNextNonce = new NativeFunction("aviary_node_next_nonce", LONG, ADDRESS, ADDRESS);
        nodeBlockAt = new NativeFunction("aviary_node_block_at", BUFFER, ADDRESS, LONG);
        nodeSubmitTx = new NativeFunction("aviary_node_submit_tx", BUFFER, ADDRESS, ADDRESS, LONG);
        nodeSubmitKs = new NativeFunction("aviary_node_submit_transfer_keystore", BUFFER, ADDRESS, ADDRESS, ADDRESS, ADDRESS, LONG, LONG, LONG);
        ksSign = new NativeFunction("aviary_keystore_sign_transfer", BUFFER, ADDRESS, LONG, ADDRESS, ADDRESS, LONG, LONG, LONG);
        ksPublicKey = new NativeFunction("aviary_keystore_public_key", BUFFER, ADDRESS, ADDRESS);
        ksHas = new NativeFunction("aviary_keystore_has", INT, ADDRESS, ADDRESS);
        ksAddresses = new NativeFunction("aviary_keystore_addresses", BUFFER, ADDRESS);
        ksLock = new NativeFunction("aviary_keystore_lock", VOID, ADDRESS);
        netNew = new NativeFunction("aviary_net_node_new", ADDRESS, ADDRESS, LONG, INT, ADDRESS, LONG, ADDRESS, LONG, LONG);
        netAddPeer = new NativeFunction("aviary_net_node_add_peer", VOID, ADDRESS, INT);
        netSetTxs = new NativeFunction("aviary_net_node_set_transactions", INT, ADDRESS, ADDRESS, LONG);
        netStart = new NativeFunction("aviary_net_node_start", BUFFER, ADDRESS);
        netOnGossip = new NativeFunction("aviary_net_node_on_gossip", BUFFER, ADDRESS, INT, ADDRESS, LONG);
        netOnTimeout = new NativeFunction("aviary_net_node_on_timeout", BUFFER, ADDRESS, BYTE, INT);
        netAdvance = new NativeFunction("aviary_net_node_advance", BUFFER, ADDRESS);
        netCommitted = new NativeFunction("aviary_net_node_committed", INT, ADDRESS);
        netHeight = new NativeFunction("aviary_net_node_height", LONG, ADDRESS);
        netPeerBanned = new NativeFunction("aviary_net_node_peer_banned", INT, ADDRESS, INT);
        netReplayLog = new NativeFunction("aviary_net_node_replay_log", BUFFER, ADDRESS);
        netTip = new NativeFunction("aviary_net_node_tip", BUFFER, ADDRESS);
        netStateRoot = new NativeFunction("aviary_net_node_state_root", BUFFER, ADDRESS);
        netBalance = new NativeFunction("aviary_net_node_balance", LONG, ADDRESS, ADDRESS);
        netProve = new NativeFunction("aviary_net_node_prove_account", BUFFER, ADDRESS, ADDRESS);
        netRecordH = new NativeFunction("aviary_net_node_record", BUFFER, ADDRESS, ADDRESS);
        netRecordNonceH = new NativeFunction("aviary_net_node_record_nonce", LONG, ADDRESS, ADDRESS);
        netProveRecordH = new NativeFunction("aviary_net_node_prove_record", BUFFER, ADDRESS, ADDRESS);
        netFree = new NativeFunction("aviary_net_node_free", VOID, ADDRESS);
        netDrainEvents = new NativeFunction("aviary_net_node_drain_events", BUFFER, ADDRESS);
        netSetEventHook = new NativeFunction("aviary_net_node_set_event_hook", VOID, ADDRESS, ADDRESS, ADDRESS);
        netMetrics = new NativeFunction("aviary_net_node_metrics", BUFFER, ADDRESS);
        secIdentity = new NativeFunction("aviary_secure_identity_generate", BUFFER);
        secInitiate = new NativeFunction("aviary_secure_initiate", ADDRESS, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        secAccept = new NativeFunction("aviary_secure_accept", ADDRESS, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        secHandshake = new NativeFunction("aviary_secure_handshake_message", BUFFER, ADDRESS);
        secComplete = new NativeFunction("aviary_secure_complete", INT, ADDRESS, ADDRESS, LONG);
        secOpen = new NativeFunction("aviary_secure_open", INT, ADDRESS);
        secPeer = new NativeFunction("aviary_secure_peer_identity", BUFFER, ADDRESS);
        secEncrypt = new NativeFunction("aviary_secure_encrypt", BUFFER, ADDRESS, ADDRESS, LONG);
        secDecrypt = new NativeFunction("aviary_secure_decrypt", BUFFER, ADDRESS, ADDRESS, LONG);
        secFree = new NativeFunction("aviary_secure_free", VOID, ADDRESS);
        hashH = new NativeFunction("aviary_hash", BUFFER, ADDRESS, LONG);
        encodedHeaderHashH = new NativeFunction("aviary_encoded_header_hash", BUFFER, ADDRESS, LONG);
        registrarEncode = new NativeFunction("aviary_registrar_encode", BUFFER, BYTE, ADDRESS, LONG);
        dynPolicyEncode = new NativeFunction("aviary_dynamic_subchain_policy_encode", BUFFER, BYTE, INT, SHORT, SHORT, SHORT, BYTE, ADDRESS, LONG, ADDRESS, LONG);
        opRegisterH = new NativeFunction("aviary_subchain_op_register", BUFFER, INT, LONG, ADDRESS, LONG);
        opCloseH = new NativeFunction("aviary_subchain_op_close", BUFFER, INT, LONG, LONG, LONG, ADDRESS);
        opSetRegistrarsH = new NativeFunction("aviary_subchain_op_set_registrars", BUFFER, INT, LONG, BYTE, ADDRESS, LONG);
        opDigestH = new NativeFunction("aviary_subchain_op_digest", BUFFER, ADDRESS, LONG, LONG, ADDRESS);
        opSignH = new NativeFunction("aviary_subchain_op_sign", BUFFER, ADDRESS, LONG, LONG, ADDRESS, SHORT, BYTE, ADDRESS, LONG);
        opAddApprovalH = new NativeFunction("aviary_subchain_op_add_approval", BUFFER, ADDRESS, LONG, SHORT, ADDRESS, LONG);
        chainProposeSubchain = new NativeFunction("aviary_chain_propose_subchain", BUFFER, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        chainRegistryCounts = new NativeFunction("aviary_chain_registry_counts", INT, ADDRESS, ADDRESS, ADDRESS, ADDRESS);
        chainChildRecord = new NativeFunction("aviary_chain_child_record", BUFFER, ADDRESS, LONG);
        chainChildProof = new NativeFunction("aviary_chain_child_proof", BUFFER, ADDRESS, LONG);
        childProofVerify = new NativeFunction("aviary_child_proof_verify", BUFFER, ADDRESS, ADDRESS, LONG);
        chainPendingAnchor = new NativeFunction("aviary_chain_pending_anchor", BUFFER, ADDRESS, ADDRESS, SHORT);
        chainSubchainHopV2 = new NativeFunction("aviary_chain_subchain_hop_v2", BUFFER, ADDRESS, LONG);
        subchainProofV2Encode = new NativeFunction("aviary_subchain_proof_v2_encode", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        subchainProofV2Verify = new NativeFunction("aviary_subchain_proof_v2_verify", INT, ADDRESS, ADDRESS, LONG);
        chainTipH = new NativeFunction("aviary_chain_tip", BUFFER, ADDRESS);
        chainSnapshotH = new NativeFunction("aviary_chain_snapshot", BUFFER, ADDRESS);
        chainRestoreH = new NativeFunction("aviary_chain_restore", ADDRESS, ADDRESS, LONG, INT, ADDRESS, LONG, ADDRESS, LONG, ADDRESS, LONG);
        chainSnapshotErrorH = new NativeFunction("aviary_chain_snapshot_error", BUFFER, ADDRESS, LONG, ADDRESS, LONG);
        chainArchiveEnable = new NativeFunction("aviary_chain_archive_enable", INT, ADDRESS);
        chainArchiveRange = new NativeFunction("aviary_chain_archive_range", INT, ADDRESS, ADDRESS, ADDRESS);
        chainArchivedBlock = new NativeFunction("aviary_chain_archived_block", BUFFER, ADDRESS, LONG);
        chainArchivedCert = new NativeFunction("aviary_chain_archived_certificate", BUFFER, ADDRESS, LONG);
        chainArchivePrune = new NativeFunction("aviary_chain_archive_prune", LONG, ADDRESS, LONG);
        treeSnapshot = new NativeFunction("aviary_chain_tree_snapshot", BUFFER, ADDRESS);
        treeRestore = new NativeFunction("aviary_chain_tree_restore", ADDRESS, ADDRESS, LONG, ADDRESS, LONG);
        try { if ((int) init.invoke() != 0) throw new IllegalStateException("init failed"); }
        catch (Throwable t) { throw failure(t); }
    }

    public record Account(byte[] secret, byte[] publicKey, byte[] address) {}

    public String version()        { return text(version); }
    public String cryptoBackend()  { return text(backend); }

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
        private final NativeHandle h;
        Ceremony(byte[] groupPK, byte[] message, byte[][] commitments) {
            int total = 0; for (byte[] c : commitments) total += c.length;
            byte[] roster = new byte[total]; int o = 0;
            for (byte[] c : commitments) { System.arraycopy(c, 0, roster, o, c.length); o += c.length; }
            long raw;
            try {
                raw = (long) thCerNew.invoke(groupPK, message, (long) message.length, roster, (long) roster.length);
            } catch (Throwable e) { throw failure(e); }
            if (raw == 0) throw new IllegalStateException("threshold ceremony creation failed");
            h = new NativeHandle(raw, thCerFree);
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
        @Override public void close() { h.close(); }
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
        private final NativeHandle h;
        SealedMempool(long capacity) {
            long raw;
            try { raw = (long) smNew.invoke(capacity); } catch (Throwable e) { throw failure(e); }
            h = new NativeHandle(raw, smFree);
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
        @Override public void close() { h.close(); }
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
        /** The answer to an admission challenge wire from a peer holding credential under this policy. */
        public byte[] admissionAnswer(byte[] credential, byte[] wire) {
            return call(admAnswer, encoded, (long) encoded.length, credential, (long) credential.length, wire, (long) wire.length);
        }
        /** The 32-byte commitment to commit into genesis. */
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
        private final NativeHandle h;
        CredentialGate(CredentialPolicy policy) {
            long raw;
            try { raw = (long) credGateNew.invoke(policy.encoded, (long) policy.encoded.length); }
            catch (Throwable e) { throw failure(e); }
            h = new NativeHandle(raw, credGateFree);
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
        @Override public void close() { h.close(); }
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
        private final NativeHandle h;
        Chain(long raw) { h = new NativeHandle(raw, chainFree); }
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
            if (!h.isOpen()) return;
            eventHandle = hookEvents(chainSetEventHook, h, eventHandle, null);
            h.close();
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
            try {
                int[] records = new int[1], open = new int[1], epoch = new int[1];
                if ((int) chainRegistryCounts.invoke(h, new NativeOut(records), new NativeOut(open), new NativeOut(epoch)) != 1) return null;
                return new RegistryCounts(Integer.toUnsignedLong(records[0]), Integer.toUnsignedLong(open[0]), Integer.toUnsignedLong(epoch[0]));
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
            try {
                long[] first = new long[1], last = new long[1];
                if ((int) chainArchiveRange.invoke(h, new NativeOut(first), new NativeOut(last)) != 1) return null;
                return new ArchiveRange(first[0], last[0]);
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
        private final NativeHandle h;
        LightClient(long chainId, java.util.List<ValidatorEntry> validators, byte[] trustedHeader) {
            byte[] vs = encodeValidatorSet(validators);
            long raw;
            try { raw = (long) lcNew.invoke(chainId, vs, (long) vs.length, trustedHeader, (long) trustedHeader.length); } catch (Throwable e) { throw failure(e); }
            if (raw == 0) throw new IllegalArgumentException("light client: malformed validator set or header");
            h = new NativeHandle(raw, lcFree);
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
        @Override public void close() { h.close(); }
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

    /** A built family driven in-process: produce() anchors children upward; proveAccount() proves any descendant from the root. */
    public final class ChainTree implements AutoCloseable, Callbacks.Family {
        private final NativeHandle h;
        private final long hooks;
        public java.util.function.BiConsumer<Long, byte[]> onFinalized;
        public java.util.function.BiFunction<Long, Long, byte[][]> txSource;
        ChainTree(TreeNode root) {
            byte[] spec = encodeTreeNode(root);
            String err = chainTreeSpecError(spec);
            if (!err.isEmpty()) throw new IllegalArgumentException("chain tree: " + err);
            long raw;
            try { raw = (long) treeBuild.invoke(spec, (long) spec.length); } catch (Throwable e) { throw failure(e); }
            if (raw == 0) throw new IllegalArgumentException("chain tree: build rejected (unknown mixture or posture-forbidden engine)");
            h = new NativeHandle(raw, treeFree);
            hooks = attachHooks();
        }
        ChainTree(TreeNode root, byte[] snapshot) {
            byte[] spec = encodeTreeNode(root);
            long raw;
            try { raw = (long) treeRestore.invoke(spec, (long) spec.length, snapshot, (long) snapshot.length); } catch (Throwable e) { throw failure(e); }
            if (raw == 0) throw new IllegalArgumentException("chain tree: restore refused (another family, or a malformed snapshot)");
            h = new NativeHandle(raw, treeFree);
            hooks = attachHooks();
        }
        private long attachHooks() {
            long context = Callbacks.register(this);
            try {
                treeSetFinalized.invoke(h, Callback.FINALIZED, context);
                treeSetTxSource.invoke(h, Callback.TRANSACTIONS, context);
            } catch (Throwable e) { throw failure(e); }
            return context;
        }
        @Override public void finalized(long chainId, byte[] block) {
            if (onFinalized != null) onFinalized.accept(chainId, block);
        }
        @Override public byte[] transactions(long chainId, long timestamp) {
            if (txSource == null) return null;
            byte[][] encoded = txSource.apply(chainId, timestamp);
            return blobList(encoded == null ? new byte[0][] : encoded);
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
        @Override public void close() { h.close(); Callbacks.remove(hooks); }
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
        long h;
        try { h = (long) chainRestoreH.invoke(genesis, (long) genesis.length, me, blsPub, (long) blsPub.length, blsSec, (long) blsSec.length, snapshot, (long) snapshot.length); }
        catch (Throwable e) { throw failure(e); }
        if (h != 0) return new Chain(h);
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

    /** Register a Java {@link ForeignEngine} under id (chain identity - never rename). */
    public boolean registerEngine(String id, ForeignEngine engine, boolean grindProof) {
        try { return (int) regAddEngine.invoke(id, Callback.JUSTIFY, Callback.VERIFY, Callbacks.register(engine), grindProof ? 1 : 0) == 1; }
        catch (Throwable e) { throw failure(e); }
    }
    /** Register a Java proposer policy under id. Must be deterministic. */
    public boolean registerProposer(String id, ForeignProposer policy) {
        try { return (int) regAddProposer.invoke(id, Callback.PROPOSER, Callbacks.register(policy)) == 1; }
        catch (Throwable e) { throw failure(e); }
    }

    /** Assemble for validator me. Returns null on any fail-closed reject (unknown id, state mismatch, posture-forbidden engine). */
    public Chain assembleChain(byte[] genesis, int me, byte[] blsPub, byte[] blsSec) {
        try {
            long h = (long) chainAssemble.invoke(genesis, (long) genesis.length, me, blsPub, (long) blsPub.length, blsSec, (long) blsSec.length);
            return h == 0 ? null : new Chain(h);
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
            long h = (long) nodeNew.invoke(chainId);
            if (h == 0) throw new IllegalStateException("node create failed");
            return new Node(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** Create a custodial key store protected by {@code passphrase} (unlocked). */
    public KeyStore createKeyStore(String passphrase) {
        try {
            long h = (long) ksNew.invoke(passphrase);
            if (h == 0) throw new IllegalStateException("keystore create failed");
            return new KeyStore(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** Load a serialised key store. It comes back LOCKED - call unlock(). */
    public KeyStore loadKeyStore(byte[] blob) {
        try {
            long h = (long) ksLoad.invoke(blob, (long) blob.length);
            if (h == 0) throw new IllegalStateException("keystore load failed");
            return new KeyStore(h);
        } catch (Throwable t) { throw failure(t); }
    }

    /** A custodial store that seals account signing secrets at rest. */
    public final class KeyStore implements AutoCloseable {
        private final NativeHandle ks;
        private KeyStore(long raw) { ks = new NativeHandle(raw, ksFree); }

        /** Seal an account's secret; returns its 32-byte address. Requires unlocked. */
        public byte[] addAccount(byte[] pub, byte[] secret) {
            try {
                byte[] address = new byte[32];
                int rc = (int) ksAdd.invoke(ks, pub, (long) pub.length, secret, (long) secret.length, new NativeOut(address));
                if (rc != 0) throw new IllegalStateException("keystore add account failed (locked?)");
                return address;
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

        @Override public void close() { ks.close(); }
    }

    /** A running chain node. */
    public final class Node implements AutoCloseable {
        private final NativeHandle node;
        private long eventHandle;
        private Node(long raw) { node = new NativeHandle(raw, nodeFree); }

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
            try {
                long[] height = new long[1];
                if ((int) produce.invoke(node, ts, new NativeOut(height)) != 0) throw new IllegalStateException("produce failed");
                return height[0];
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
            eventHandle = hookEvents(nodeSetEventHook, node, eventHandle, hook);
        }
        private long u64(NativeFunction mh) { try { return (long) mh.invoke(node); } catch (Throwable t) { throw failure(t); } }
        private long u64a(NativeFunction mh, byte[] a) { try { return (long) mh.invoke(node, a); } catch (Throwable t) { throw failure(t); } }
        @Override public void close() {
            if (!node.isOpen()) return;
            if (eventHandle != 0) setEventHook(null);
            node.close();
        }
    }

    // -- Persistence, networking and secure sessions --
    /** Rebuilds a node from Node#snapshot, replaying every block through consensus. Throws on a malformed blob. */
    public Node restoreNode(byte[] snapshot) { return restoreNode(snapshot, false); }
    /** Like restoreNode; with replay every archived block goes through consensus again (slow; audits the archive). */
    public Node restoreNode(byte[] snapshot, boolean replay) {
        try {
            long h = (long) (replay ? nodeRestoreReplay : nodeRestore).invoke(snapshot, (long) snapshot.length);
            if (h == 0) throw new IllegalArgumentException("node restore refused (malformed snapshot)");
            return new Node(h);
        } catch (Throwable t) { throw failure(t); }
    }
    /** Points the hook of an object at hook, or clears it when null, and returns the new context, 0 when cleared. */
    private long hookEvents(NativeFunction setter, NativeHandle object, long previous, java.util.function.Consumer<String> hook) {
        long context = hook == null ? 0 : Callbacks.register(hook);
        try {
            if (previous != 0 || context != 0) setter.invoke(object, hook == null ? null : Callback.EVENT, context);
        } catch (Throwable t) {
            Callbacks.remove(context);
            throw failure(t);
        }
        Callbacks.remove(previous);
        return context;
    }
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
        private final NativeHandle h;
        private NetNode(long raw) { h = new NativeHandle(raw, netFree); }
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
            if (!h.isOpen()) return;
            eventHandle = hookEvents(netSetEventHook, h, eventHandle, null);
            h.close();
        }
    }
    /** A consensus node for validator me of genesis, or an observer when me is NET_OBSERVER (bls key may then be null). */
    public NetNode newNetNode(byte[] genesis, int me, PortableAccount blsKey, long timestamp) {
        byte[] pk = blsKey == null ? new byte[0] : blsKey.publicKey(), sk = blsKey == null ? new byte[0] : blsKey.secret();
        try {
            long h = (long) netNew.invoke(genesis, (long) genesis.length, me, pk, (long) pk.length, sk, (long) sk.length, timestamp);
            if (h == 0) throw new IllegalArgumentException("net node: malformed genesis or key");
            return new NetNode(h);
        } catch (Throwable t) { throw failure(t); }
    }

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
    public AddressBook newAddressBook() { return new AddressBook((long) invokeNoArg(bookNew)); }
    /** A book decoded from its canonical encoding; records are verified only when merged. */
    public AddressBook decodeAddressBook(byte[] encoded) {
        try {
            long b = (long) bookDecode.invoke(encoded, (long) encoded.length);
            if (b == 0) throw new IllegalArgumentException("address book: malformed encoding");
            return new AddressBook(b);
        } catch (Throwable t) { throw failure(t); }
    }
    private Object invokeNoArg(NativeFunction mh) { try { return mh.invoke(); } catch (Throwable t) { throw failure(t); } }
    /** The peer records a node knows. add is the trusted local path; merge verifies every record and never overwrites a known id. */
    public final class AddressBook implements AutoCloseable {
        private final NativeHandle h;
        private AddressBook(long raw) { h = new NativeHandle(raw, bookFree); }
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
        @Override public void close() { h.close(); }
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
        try { return NoiseSession.of(this, (long) noiseInitiate.invoke(id, (long) id.length, prologue, (long) prologue.length)); }
        catch (Throwable t) { throw failure(t); }
    }
    /** The accepting side, from msg0: its handshakeMessage is msg1. */
    public NoiseSession acceptNoiseSession(NoiseIdentity me, byte[] msg0, byte[] prologue) {
        byte[] id = noiseBlob(me);
        try { return NoiseSession.of(this, (long) noiseAccept.invoke(id, (long) id.length, msg0, (long) msg0.length, prologue, (long) prologue.length)); }
        catch (Throwable t) { throw failure(t); }
    }
    /** A Noise XX link with a post quantum identity proof; confidentiality is X25519. Pin peerIdentity. */
    public static final class NoiseSession implements AutoCloseable {
        private final Aviary bc;
        private final NativeHandle h;
        private NoiseSession(Aviary bc, long raw) { this.bc = bc; h = new NativeHandle(raw, bc.noiseFree); }
        static NoiseSession of(Aviary bc, long h) {
            if (h == 0) throw new IllegalArgumentException("noise: session refused");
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
        @Override public void close() { h.close(); }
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
    /** A fresh long term identity. */
    public SecureIdentity generateSecureIdentity() {
        byte[][] p = splitBlobList(invokePtrRes(secIdentity));
        return new SecureIdentity(new PortableAccount(p[0], p[1]), new PortableAccount(p[2], p[3]));
    }
    private byte[] invokePtrRes(NativeFunction mh) { try { return (byte[]) mh.invoke(); } catch (Throwable t) { throw failure(t); } }
    /** A confidential, mutually authenticated, post quantum hybrid link. Pin peerIdentity against the key you expect. */
    public final class SecureSession implements AutoCloseable {
        private final NativeHandle h;
        private SecureSession(long raw) { h = new NativeHandle(raw, secFree); }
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
        @Override public void close() { h.close(); }
    }
    /** Dialing side: encapsulates to the responder's KEM public key and authenticates with sig. */
    public SecureSession initiateSecureSession(byte[] responderKemPublic, PortableAccount sig) {
        try {
            long h = (long) secInitiate.invoke(responderKemPublic, (long) responderKemPublic.length,
                    sig.publicKey(), (long) sig.publicKey().length, sig.secret(), (long) sig.secret().length);
            if (h == 0) throw new IllegalArgumentException("secure session: initiate failed");
            return new SecureSession(h);
        } catch (Throwable t) { throw failure(t); }
    }
    /** Accepting side: consumes the initiator's first message under me; open at once. */
    public SecureSession acceptSecureSession(SecureIdentity me, byte[] firstMessage) {
        try {
            long h = (long) secAccept.invoke(
                    me.kem().publicKey(), (long) me.kem().publicKey().length, me.kem().secret(), (long) me.kem().secret().length,
                    me.sig().publicKey(), (long) me.sig().publicKey().length, me.sig().secret(), (long) me.sig().secret().length,
                    firstMessage, (long) firstMessage.length);
            if (h == 0) throw new IllegalArgumentException("secure session: initiator refused");
            return new SecureSession(h);
        } catch (Throwable t) { throw failure(t); }
    }

    // -- Plumbing --------------------------------------------------------------
    /** What a failed call throws: the engine's own exception when there is one, never wrapped in another. */
    private static RuntimeException failure(Throwable t) {
        if (t instanceof Error e) throw e;
        return t instanceof RuntimeException e ? e : new IllegalStateException(t);
    }
    private String text(NativeFunction mh) { return (String) invokeNoArg(mh); }
    private byte[] invokeRes(NativeFunction mh, NativeHandle object) { return call(mh, object); }
    private byte[] call1(NativeFunction mh, byte[] in) { return call(mh, in); }

    /** Nothing is held per instance: every node, chain and session is closed on
     *  its own, and the engine stays loaded for the life of the process, since
     *  threads that called into it run its cleanup when they end. */
    @Override public void close() {}
}
