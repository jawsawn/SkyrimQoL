; Passes every function in exports.def on to the real DLL without touching its arguments.
; The address is looked up on the first call, then reused.
EXTERN ResolveForward:PROC
PUBLIC g_forward, g_forwardNames

.data
g_forward       dq 143 dup (0)
g_forwardNames  LABEL QWORD

forward_index = 0
FORWARD MACRO fn
    LOCAL text, first
    .const
text    db "&fn", 0
    .data
    dq OFFSET text
    .code
Fwd_&fn PROC
    mov     rax, QWORD PTR [g_forward + forward_index * 8]
    test    rax, rax
    jz      first
    jmp     rax
first:
    mov     eax, forward_index
    jmp     ResolveAndJump
Fwd_&fn ENDP
    forward_index = forward_index + 1
ENDM

.code
; eax = index. These functions only take integers and pointers, so xmm registers need no saving.
ResolveAndJump PROC FRAME
    mov     QWORD PTR [rsp+8], rcx
    mov     QWORD PTR [rsp+10h], rdx
    mov     QWORD PTR [rsp+18h], r8
    mov     QWORD PTR [rsp+20h], r9
    sub     rsp, 28h
    .allocstack 28h
    .endprolog
    mov     ecx, eax
    call    ResolveForward
    mov     rcx, QWORD PTR [rsp+30h]
    mov     rdx, QWORD PTR [rsp+38h]
    mov     r8, QWORD PTR [rsp+40h]
    mov     r9, QWORD PTR [rsp+48h]
    add     rsp, 28h
    jmp     rax
ResolveAndJump ENDP

    FORWARD HidD_FlushQueue
    FORWARD HidD_FreePreparsedData
    FORWARD HidD_GetAttributes
    FORWARD HidD_GetConfiguration
    FORWARD HidD_GetFeature
    FORWARD HidD_GetHidGuid
    FORWARD HidD_GetIndexedString
    FORWARD HidD_GetInputReport
    FORWARD HidD_GetManufacturerString
    FORWARD HidD_GetMsGenreDescriptor
    FORWARD HidD_GetNumInputBuffers
    FORWARD HidD_GetPhysicalDescriptor
    FORWARD HidD_GetPreparsedData
    FORWARD HidD_GetProductString
    FORWARD HidD_GetSerialNumberString
    FORWARD HidD_Hello
    FORWARD HidD_SetConfiguration
    FORWARD HidD_SetFeature
    FORWARD HidD_SetNumInputBuffers
    FORWARD HidD_SetOutputReport
    FORWARD HidP_GetButtonArray
    FORWARD HidP_GetButtonCaps
    FORWARD HidP_GetCaps
    FORWARD HidP_GetData
    FORWARD HidP_GetExtendedAttributes
    FORWARD HidP_GetLinkCollectionNodes
    FORWARD HidP_GetScaledUsageValue
    FORWARD HidP_GetSpecificButtonCaps
    FORWARD HidP_GetSpecificValueCaps
    FORWARD HidP_GetUsageValue
    FORWARD HidP_GetUsageValueArray
    FORWARD HidP_GetUsages
    FORWARD HidP_GetUsagesEx
    FORWARD HidP_GetValueCaps
    FORWARD HidP_GetVersionInternal
    FORWARD HidP_InitializeReportForID
    FORWARD HidP_MaxDataListLength
    FORWARD HidP_MaxUsageListLength
    FORWARD HidP_SetButtonArray
    FORWARD HidP_SetData
    FORWARD HidP_SetScaledUsageValue
    FORWARD HidP_SetUsageValue
    FORWARD HidP_SetUsageValueArray
    FORWARD HidP_SetUsages
    FORWARD HidP_TranslateUsagesToI8042ScanCodes
    FORWARD HidP_UnsetUsages
    FORWARD HidP_UsageListDifference
    FORWARD DllCanUnloadNow
    FORWARD DllGetClassObject
    FORWARD Private1
    FORWARD SvchostPushServiceGlobals
    FORWARD WinHttpAddRequestHeaders
    FORWARD WinHttpAddRequestHeadersEx
    FORWARD WinHttpAutoProxySvcMain
    FORWARD WinHttpCheckPlatform
    FORWARD WinHttpCloseHandle
    FORWARD WinHttpConnect
    FORWARD WinHttpConnectionDeletePolicyEntries
    FORWARD WinHttpConnectionDeletePolicyEntriesByAppSid
    FORWARD WinHttpConnectionDeleteProxyInfo
    FORWARD WinHttpConnectionFreeNameList
    FORWARD WinHttpConnectionFreeProxyInfo
    FORWARD WinHttpConnectionFreeProxyList
    FORWARD WinHttpConnectionGetNameList
    FORWARD WinHttpConnectionGetProxyInfo
    FORWARD WinHttpConnectionGetProxyList
    FORWARD WinHttpConnectionOnlyConvert
    FORWARD WinHttpConnectionOnlyReceive
    FORWARD WinHttpConnectionOnlySend
    FORWARD WinHttpConnectionSetPolicyEntries
    FORWARD WinHttpConnectionSetProxyInfo
    FORWARD WinHttpConnectionUpdateIfIndexTable
    FORWARD WinHttpCrackUrl
    FORWARD WinHttpCreateProxyList
    FORWARD WinHttpCreateProxyManager
    FORWARD WinHttpCreateProxyResolver
    FORWARD WinHttpCreateProxyResult
    FORWARD WinHttpCreateUiCompatibleProxyString
    FORWARD WinHttpCreateUrl
    FORWARD WinHttpDetectAutoProxyConfigUrl
    FORWARD WinHttpFreeProxyResult
    FORWARD WinHttpFreeProxyResultEx
    FORWARD WinHttpFreeProxySettings
    FORWARD WinHttpFreeProxySettingsEx
    FORWARD WinHttpFreeQueryConnectionGroupResult
    FORWARD WinHttpGetDefaultProxyConfiguration
    FORWARD WinHttpGetIEProxyConfigForCurrentUser
    FORWARD WinHttpGetProxyForUrl
    FORWARD WinHttpGetProxyForUrlEx
    FORWARD WinHttpGetProxyForUrlEx2
    FORWARD WinHttpGetProxyForUrlHvsi
    FORWARD WinHttpGetProxyResult
    FORWARD WinHttpGetProxyResultEx
    FORWARD WinHttpGetProxySettingsEx
    FORWARD WinHttpGetProxySettingsResultEx
    FORWARD WinHttpGetProxySettingsVersion
    FORWARD WinHttpGetTunnelSocket
    FORWARD WinHttpOpen
    FORWARD WinHttpOpenRequest
    FORWARD WinHttpPacJsWorkerMain
    FORWARD WinHttpProbeConnectivity
    FORWARD WinHttpProtocolCompleteUpgrade
    FORWARD WinHttpProtocolReceive
    FORWARD WinHttpProtocolSend
    FORWARD WinHttpQueryAuthSchemes
    FORWARD WinHttpQueryConnectionGroup
    FORWARD WinHttpQueryDataAvailable
    FORWARD WinHttpQueryHeaders
    FORWARD WinHttpQueryHeadersEx
    FORWARD WinHttpQueryOption
    FORWARD WinHttpReadData
    FORWARD WinHttpReadDataEx
    FORWARD WinHttpReadProxySettings
    FORWARD WinHttpReadProxySettingsHvsi
    FORWARD WinHttpReceiveResponse
    FORWARD WinHttpRefreshProxySettings
    FORWARD WinHttpRegisterProxyChangeNotification
    FORWARD WinHttpResetAutoProxy
    FORWARD WinHttpResolverGetProxyForUrl
    FORWARD WinHttpSaveProxyCredentials
    FORWARD WinHttpSendRequest
    FORWARD WinHttpSetCredentials
    FORWARD WinHttpSetDefaultProxyConfiguration
    FORWARD WinHttpSetOption
    FORWARD WinHttpSetProxySettingsPerUser
    FORWARD WinHttpSetSecureLegacyServersAppCompat
    FORWARD WinHttpSetStatusCallback
    FORWARD WinHttpSetTimeouts
    FORWARD WinHttpTimeFromSystemTime
    FORWARD WinHttpTimeToSystemTime
    FORWARD WinHttpUnregisterProxyChangeNotification
    FORWARD WinHttpWebSocketClose
    FORWARD WinHttpWebSocketCompleteUpgrade
    FORWARD WinHttpWebSocketQueryCloseStatus
    FORWARD WinHttpWebSocketReceive
    FORWARD WinHttpWebSocketSend
    FORWARD WinHttpWebSocketShutdown
    FORWARD WinHttpWriteData
    FORWARD WinHttpWriteProxySettings
    FORWARD DirectInput8Create
    FORWARD DllRegisterServer
    FORWARD DllUnregisterServer
    FORWARD GetdfDIJoystick
END
