#ifndef _USB_CORE_H
#define _USB_CORE_H

#ifndef __cplusplus
#include <LouAPI.h>
#else
#include <LouDDK.h>
extern "C" {
#endif

struct _USB_HCD_OBJECT;

typedef struct _LOUSINE_USB_DEVICE_TABLE{
	uint16_t VendorID;
	uint16_t DeviceID;
	uint8_t  BaseClass;
	uint8_t  SubClass;
	uint8_t	 Protocol;
	uint8_t	 InterfaceNumber;
	uint64_t BoardID;
	uint64_t DriverData;
	bool     SimpleEntry;
	bool 	 SimpleWithClass;
	bool 	 GenericEntry;
}LOUSINE_USB_DEVICE_TABLE, * PLOUSINE_USB_DEVICE_TABLE;

typedef struct PACKED _USB_DEVICE_DESCRIPTOR_HEADER{
    UINT8   Length;
    UINT8   DescriptorType;
}USB_DEVICE_DESCRIPTOR_HEADER, * PUSB_DEVICE_DESCRIPTOR_HEADER;

typedef struct PACKED _USB_DEVICE_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT16                          BcdUsb;
    UINT8                           DeviceClass;
    UINT8                           DeviceSubClass;
    UINT8                           DeviceProtocol;
    UINT8                           MaxPacketSize;
    UINT16                          VendorID;
    UINT16                          ProductID;
    UINT16                          BcdDevice;
    UINT8                           VendorIndex;
    UINT8                           ProductIndex;
    UINT8                           SerialNumberIndex;
    UINT8                           ConfigCount;
}USB_DEVICE_DESCRIPTOR, * PUSB_DEVICE_DESCRIPTOR;

typedef struct PACKED _USB_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT16                          TotalLength;
    UINT8                           NumInterfaces;
    UINT8                           ConfigurationValue;
    UINT8                           ConfigurationIndex;
    UINT8                           Attributes;
    UINT8                           MaxPower;
}USB_CONFIGURATION_DESCRIPTOR, * PUSB_CONFIGURATION_DESCRIPTOR, 
    USB_OTHER_SPEED_CONFIGURATION_DESCRIPTOR, * PUSB_OTHER_SPEED_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_INTERFACE_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           InterfaceNumber;
    UINT8                           AlternateSetting;
    UINT8                           NumEndpoint;
    UINT8                           InterfaceClass;
    UINT8                           InterfaceSubClass;
    UINT8                           InterfaceProtocol;
    UINT8                           InterfaceIndex;
}USB_INTERFACE_CONFIGURATION_DESCRIPTOR, * PUSB_INTERFACE_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_ENDPOINT_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           EndpointAddress;
    UINT8                           Attributes;
    UINT16                          MaxPacketSize;
    UINT8                           Interval;
}USB_ENDPOINT_CONFIGURATION_DESCRIPTOR, * PUSB_ENDPOINT_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_INTERFACE_POWER_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           CapabilitiesFlags;
    UINT8                           BusPowerSavingD1;
    UINT8                           BusPowerSavingD2;
    UINT8                           BusPowerSavingD3;
    UINT8                           AuxilleryPowerCurrent;
    UINT8                           AuxilleryPowerSavingD3;
}USB_INTERFACE_POWER_CONFIGURATION_DESCRIPTOR, * PUSB_INTERFACE_POWER_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_ON_THE_GO_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           Attributes;
    UINT16                          OtgVersion;
}USB_ON_THE_GO_CONFIGURATION_DESCRIPTOR, * PUSB_ON_THE_GO_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_DEBUG_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           DebugInEndpoint;
    UINT8                           DebugOutEndpoint;
}USB_DEBUG_CONFIGURATION_DESCRIPTOR, * PUSB_DEBUG_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_INTERFACE_ASSOCIATION_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           FirstInterface;
    UINT8                           InterfaceCount;
    UINT8                           FunctionClass;
    UINT8                           FunctionSubClass;
    UINT8                           FunctionSubProtocol;
    UINT8                           FunctionIndex;
}USB_INTERFACE_ASSOCIATION_CONFIGURATION_DESCRIPTOR, * PUSB_INTERFACE_ASSOCIATION_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_SS_ENDPOINT_COMPANION_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT8                           MaxBurst;
    UINT8                           Attributes;
    UINT16                          BytesPerInterval;
}USB_SS_ENDPOINT_COMPANION_CONFIGURATION_DESCRIPTOR, * PUSB_SS_ENDPOINT_COMPANION_CONFIGURATION_DESCRIPTOR;

typedef struct PACKED _USB_SS_ISOCH_ENDPOINT_COMPANION_CONFIGURATION_DESCRIPTOR{
    USB_DEVICE_DESCRIPTOR_HEADER    Header;
    UINT16                          Reserved;
    UINT32                          BytesPerInterval;
}USB_SS_ISOCH_ENDPOINT_COMPANION_CONFIGURATION_DESCRIPTOR, * PUSB_SS_ISOCH_ENDPOINT_COMPANION_CONFIGURATION_DESCRIPTOR;

typedef enum{
    USB_CONFIGURATION_TYPE_CONFIG                       = 0x02,
    USB_CONFIGURATION_TYPE_INTERFACE                    = 0x04,
    USB_CONFIGURATION_TYPE_ENDPOINT                     = 0x05,
    USB_CONFIGURATION_TYPE_OTHER_SPEED_CONFIG           = 0x07,
    USB_CONFIGURATION_TYPE_INTERFACE_POWER              = 0x08,
    USB_CONFIGURATION_TYPE_ON_THE_GO                    = 0x09,
    USB_CONFIGURATION_TYPE_DEBUG                        = 0x0A,
    USB_CONFIGURATION_TYPE_INTERFACE_ASSOCIATION        = 0x0B,
    USB_CONFIGURATION_TYPE_CLASS_SPECIFIC_FUNCTION      = 0x21,
    USB_CONFIGURATION_TYPE_CLASS_SPECIFIC_REPORT        = 0x22,
    USB_CONFIGURATION_TYPE_CLASS_SPECIFIC_PHYSICAL      = 0x23,
    USB_CONFIGURATION_TYPE_CLASS_SPECIFIC_INTERFACE     = 0x24,
    USB_CONFIGURATION_TYPE_CLASS_SPECIFIC_ENDPOINT      = 0x25,
    USB_CONFIGURATION_TYPE_SS_ENDPOINT_COMPANTION       = 0x30, 
    USB_CONFIGURATION_TYPE_SS_ISOCH_ENDPOINT_COMPANTION = 0x31, 
    USB_CONFIGURATION_TYPE_VENDOR_SPECIFIC              = 0xFF,
}USB_STANDARD_CONFIGURATION_DESCRIPTOR_TYPES;

#ifndef _USER_MODE_CODE_


#define USBHCD_FLAGS_VERSION_MASK       0x0F
#define USBHCD_FLAGS_VERSION_SHIFT      0
#define USBHCD_FLAGS_GET_VERSION(f)     ((f >> USBHCD_FLAGS_VERSION_SHIFT) & USBHCD_FLAGS_VERSION_MASK)
#define USBHCD_FLAGS_SET_VERSION(x)     ((x & USBHCD_FLAGS_VERSION_MASK) << USBHCD_FLAGS_VERSION_SHIFT)

typedef enum {
    RHPORT_STATUS_NEEDS_RESET = 0,
    RHPORT_STATUS_RUNNING,
    RHPORT_STATUS_IDLE,
    RHPORT_STATUS_NO_DEVICE,
}RHPORT_STATUS;

struct _USB_DEVICE_OBJECT;
struct _USB_PIPE_OBJECT;

typedef enum {
    USB_ENDPOINT_DIRECTION_IN = 0,
    USB_ENDPOINT_DIRECTION_OUT,
    USB_ENDPOINT_DIRECTION_IO,
}USB_ENDPOINT_DIRECTION;



typedef struct _USB_ENDPOINT_OBJECT{
    struct _USB_PIPE_OBJECT*    PipeObject;
    USB_ENDPOINT_DIRECTION      Direction;
    SIZE                        MaxPacketSize;
    PVOID                       HcdEndpointPrivateData;
}USB_ENDPOINT_OBJECT, * PUSB_ENDPOINT_OBJECT;

#define USB_PIPE_FLAGS_INOUT_MASK           0x03
#define USB_PIPE_FLAGS_INOUT_SHIFT          0
#define USB_PIPE_FLAGS_GET_INOUT(f)         ((f >> USB_PIPE_FLAGS_INOUT_SHIFT) & USB_PIPE_FLAGS_INOUT_MASK)
#define USB_PIPE_FLAGS_SET_INOUT(f)         ((f & USB_PIPE_FLAGS_INOUT_MASK) << USB_PIPE_FLAGS_INOUT_SHIFT)
#define USB_PIPE_FLAGS_HAS_INPUT            0x01
#define USB_PIPE_FLAGS_HAS_OUTPUT           0x02
#define USB_PIPE_FLAGS_IOFLAG_TO_VECTOR(f)  (f - 1)

#define USB_PIPE_FLAGS_TYPE_MASK            0x07
#define USB_PIPE_FLAGS_TYPE_SHIFT           2
#define USB_PIPE_FLAGS_GET_TYPE(f)          ((f >> USB_PIPE_FLAGS_TYPE_SHIFT) & USB_PIPE_FLAGS_TYPE_MASK)
#define USB_PIPE_FLAGS_SET_TYPE(f)          ((f & USB_PIPE_FLAGS_TYPE_MASK) << USB_PIPE_FLAGS_TYPE_SHIFT)

#define USB_PIPE_FLAGS_HAS_DUAL_DIRECTION   (1 << 5)

#define USB_PIPE_TYPE_UNKOWN                0
#define USB_PIPE_TYPE_CONTROL               1
#define USB_PIPE_TYPE_BULK                  2
#define USB_PIPE_TYPE_INTERRUPT             3
#define USB_PIPE_TYPE_ISOCH                 4


typedef struct _USB_PIPE_OBJECT{
    ListHeader                  Peers;
    struct _USB_DEVICE_OBJECT*  UsbDevice;
    SIZE                        PipeID; //ID for the endpoints
    ULONG                       PipeFlags;
    PVOID                       EpoHandle;
    PVOID                       HcdPipePrivateData;
    PUSB_ENDPOINT_OBJECT        EndpointObject[2];
}USB_PIPE_OBJECT, * PUSB_PIPE_OBJECT;

typedef enum{
    USB_DEVICE_OBJECT_STATUS_CONNECTED_WAITING_FOR_DRIVER = 0,
    USB_DEVICE_OBJECT_STATUS_CONNECTED_DRIVER_OWNED,
    USB_DEVICE_OBJECT_STATUS_DISCONNECTED_DRIVER_OWNED,
    USB_DEVICE_OBJECT_STATUS_DISCONNECTED_FINALIZING_DISCONNECT,
}USB_DEVICE_CONNECTION_STATUS;

#define USB_DEVICE_FLAG_DEVICE_IS_A_HUB         (1 << 0)

//hub flags
#define USB_DEVICE_FLAG_HUB_HAS_A_POWER_WELL    (1 << 1)

#define USB_INTERFACE_FLAG_HAS_INTERNAL_DRIVER  (1 << 0)

typedef struct _USB_DEVICE_INTERFACE_DESCRIPTOR{
    UINT8       BaseClass;
    UINT8       SubClass;
    UINT8       Protocol;
    UINT8       InterfaceNumber;
    UINT8       AlternateSetting;
    UINT8       EndpointCount;
    UINT8       InterfaceIndex;
    LPWSTR      DeviceRegistryEntry;
    HANDLE      DevManagerRegHandle;
    ULONG       InterfaceFlags;
    union{
        WORD    InternalItem;
    };
}USB_DEVICE_INTERFACE_DESCRIPTOR, * PUSB_DEVICE_INTERFACE_DESCRIPTOR,
    USB_INTERFACE_DEVICE_OBJECT, * PUSB_INTERFACE_DEVICE_OBJECT;

typedef struct _USB_DEVICE_OBJECT{
    struct _USB_DEVICE_OBJECT*          Uplink;         //Hub or similar device (if connected)
    SIZE                                UplinkPort;
    SIZE                                PortNumber;
    SIZE                                PortSpeed;
    ListHeader                          Peers;          //Current Topology Peers
    ListHeader                          Subordinates;   //Subordinate members (if Hub or similar device)
    struct _USB_HCD_OBJECT*             Hcd;
    UINT8                               DeviceAddress;
    USB_PIPE_OBJECT                     DefaultControlPipe;
    ListHeader                          PipeObjects;
    PVOID                               DevicePrivateData;
    PVOID                               HcdPrivateData;
    PVOID                               UcdPrivateData;
    ULONG                               DeviceFlags;
    SIZE                                PowerDraw;
    UINT16                              VendorID;
    UINT16                              DeviceID;
    union{
        SIZE                            RootPowerLeft; // roothub only
        SIZE                            Reserved;
    };
    SIZE                                InterfaceCount;
    PUSB_DEVICE_INTERFACE_DESCRIPTOR    Interfaces;
}USB_DEVICE_OBJECT, * PUSB_DEVICE_OBJECT;

typedef struct _USB_HCD_OPERATIONS{
    //HCD Operations
    LOUSTATUS       (*ResetHcdDevice)(struct _USB_HCD_OBJECT* Hcd);
    LOUSTATUS       (*StartHcdDevice)(struct _USB_HCD_OBJECT* Hcd);
    LOUSTATUS       (*StopHcdDevice)(struct _USB_HCD_OBJECT* Hcd);
    LOUSTATUS       (*HcdCreateEndpoint)(struct _USB_HCD_OBJECT* Hcd, PUSB_ENDPOINT_OBJECT NewEndpoint);
    LOUSTATUS       (*HcdDestroyEndpoint)(PUSB_ENDPOINT_OBJECT Endpoint);
    LOUSTATUS       (*HcdChangeEndpointPacketSize)(PUSB_ENDPOINT_OBJECT Endpoint, SIZE PacketSize);
    //Roothub Operations
    SIZE            (*GetHcdRhPortCount)(struct _USB_HCD_OBJECT* Hcd);
    RHPORT_STATUS   (*GetHcdRhPortStatus)(struct _USB_HCD_OBJECT* Hcd, UINT32 Port);
    LOUSTATUS       (*ResetRhPort)(struct _USB_HCD_OBJECT* Hcd, UINT32 Port);
    LOUSTATUS       (*StartRhPort)(struct _USB_HCD_OBJECT* Hcd, UINT32 Port);
    LOUSTATUS       (*StopRhPort)(struct _USB_HCD_OBJECT* Hcd, UINT32 Port);
    //Device Operations
    LOUSTATUS       (*DeviceAllocateAddress)(struct _USB_HCD_OBJECT* Hcd, PUSB_DEVICE_OBJECT Device);
    LOUSTATUS       (*DeviceFreeAddress)(struct _USB_HCD_OBJECT* Hcd, PUSB_DEVICE_OBJECT Device);
    //Transfer Operations
    LOUSTATUS       (*PrepTransfer)(struct _USB_TRANSFER_OBJECT* Transfer);
    LOUSTATUS       (*CommitTransfer)(struct _USB_TRANSFER_OBJECT* Transfer);
    LOUSTATUS       (*GetTransferStatus)(struct _USB_TRANSFER_OBJECT* Transfer);
    LOUSTATUS       (*CleanupTransfer)(struct _USB_TRANSFER_OBJECT* Transfer);
}USB_HCD_OPERATIONS, * PUSB_HCD_OPERATIONS;

typedef struct _USB_HCD_OBJECT{
    ListHeader              Peers;
    PPCI_DEVICE_OBJECT      PDEV;
    SIZE                    DmaTransferMinimumAlignment;
    ULONG                   HcdFlags;
    ListHeader              Companions;
    PIDENTIFICATION_RANGE   DeviceAddresses;
    PVOID                   HcdPrivateData;
    PUSB_HCD_OPERATIONS     Operations;
    LOUSINE_DMA_DEVICE      DmaDevice;
    SIZE                    HcdMaxBandwith;
    SIZE                    PortCount;
    PTHREAD                 IoQueueManager;
    mutex_t                 IoQueueLock;
    ListHeader              IoQueueItems;
    mutex_t                 IoDeQueueLock;
    ListHeader              IoDeQueueItems;
    mutex_t                 HandoffLock;
    ListHeader              HandoffQueue;
    USB_DEVICE_OBJECT       DefaultDevice;
    ListHeader              DeviceList;
    mutex_t                 PowerWellLock;
}USB_HCD_OBJECT, * PUSB_HCD_OBJECT; 


#define USB_DEVREQ_REQUEST_TYPE_RECIPIENT_DEVICE    0x00
#define USB_DEVREQ_REQUEST_TYPE_RECIPIENT_INTERFACE 0x01
#define USB_DEVREQ_REQUEST_TYPE_RECIPIENT_ENDPOINT  0x02
#define USB_DEVREQ_REQUEST_TYPE_RECIPIENT_OTHER     0x03

#define USB_DEVREQ_REQUEST_TYPE_REQUEST_STANDARD    0x00
#define USB_DEVREQ_REQUEST_TYPE_REQUEST_CLASS       0x01
#define USB_DEVREQ_REQUEST_TYPE_REQUEST_VENDOR      0x02

#define USB_DEVREQ_REQUEST_TYPE_DIRECTION_H2D       0x00
#define USB_DEVREQ_REQUEST_TYPE_DIRECTION_D2H       0x01

#define USB_DEVREQ_REQUEST_TYPE_RECIPIENT_SHIFT     0
#define USB_DEVREQ_REQUEST_TYPE_RECIPIENT_MASK      0x1F

#define USB_DEVREQ_REQUEST_TYPE_REQUEST_SHIFT       5
#define USB_DEVREQ_REQUEST_TYPE_REQUEST_MASK        0x03

#define USB_DEVREQ_REQUEST_TYPE_DIRECTION_SHIFT     7
#define USB_DEVREQ_REQUEST_TYPE_DIRECTION_MASK      1

#define USB_DEVREQ_ENCODE_REQUEST_TYPE(Recipient, Request, Direction)  (((Recipient & USB_DEVREQ_REQUEST_TYPE_RECIPIENT_MASK) << USB_DEVREQ_REQUEST_TYPE_RECIPIENT_SHIFT) | ((Request & USB_DEVREQ_REQUEST_TYPE_REQUEST_MASK) << USB_DEVREQ_REQUEST_TYPE_REQUEST_SHIFT) | ((Direction & USB_DEVREQ_REQUEST_TYPE_DIRECTION_MASK) << USB_DEVREQ_REQUEST_TYPE_DIRECTION_SHIFT))

#define USB_DEVREQ_REQUEST_GET_STATUS           0
#define USB_DEVREQ_REQUEST_CLEAR_FEATURE        1
#define USB_DEVREQ_REQUEST_SET_FEATURE          3
#define USB_DEVREQ_REQUEST_SET_ADDRESS          5
#define USB_DEVREQ_REQUEST_GET_DESCRIPTOR       6
#define USB_DEVREQ_REQUEST_SET_DESCRIPTOR       7
#define USB_DEVREQ_REQUEST_GET_CONFIGURATION    8
#define USB_DEVREQ_REQUEST_SET_CONFIGURATION    9
#define USB_DEVREQ_REQUEST_GET_INTERFACE        10
#define USB_DEVREQ_REQUEST_SET_INTERFACE        11
#define USB_DEVREQ_REQUEST_SYNC_FRAME           12

#define USB_FEATURE_RECIPIENT_ENDPOINT              0
#define USB_FEATURE_RECIPIENT_DEVICE1               1
#define USB_FEATURE_RECIPIENT_DEVICE2               2

#define USB_FEATURE_SELECTOR_ENDPOINT_HALT          0
#define USB_FEATURE_SELECTOR_DEVICE_REMOTE_WAKEUP   1
#define USB_FEATURE_SELECTOR_TEST_MODE              2

#define USB_TEST_SELECTOR_TEST_J                    0x01
#define USB_TEST_SELECTOR_TEST_K                    0x02
#define USB_TEST_SELECTOR_TEST_SE0_NAK              0x03
#define USB_TEST_SELECTOR_TEST_PACKET               0x04
#define USB_TEST_SELECTOR_TEST_FORCE_ENABLE         0x05

typedef enum{
    USB_TRANSFER_OBJECT_UNKOWN = 0,
    USB_TRANSFER_OBJECT_CONTROL,
    USB_TRANSFER_OBJECT_BULK,
    USB_TRANSFER_OBJECT_INTERRUPT,
    USB_TRANSFER_OBJECT_ISOCH,
}USB_TRANSFER_OBJECT_TYPE;

#define USB_TRANSFER_FLAG_NONE      (0)
#define USB_TRANSFER_FLAG_DATA_OUT  (1 << 0)
#define USB_TRANSFER_FLAG_NO_DATA   (1 << 1)

typedef struct _USB_TRANSFER_OBJECT{
    ListHeader                      Peers;
    USB_TRANSFER_OBJECT_TYPE        ObjectType;
    PUSB_DEVICE_OBJECT              UsbDevice;
    PUSB_PIPE_OBJECT                Pipe;
    BOOLEAN                         TransferDone;
    ULONG                           TransferFlags;
    PVOID                           HcdPrivateData;
    PVOID                           SetupData; //if control Transfer
    SIZE                            TransferSize;
    PLOUSINE_DMA_TRANSFER           Transfer;
    LOUSTATUS                       CompletionStatus;
}USB_TRANSFER_OBJECT, * PUSB_TRANSFER_OBJECT;

#ifndef _USB_CORE_INTERNALS_

DRIVER_IMPORT LOUSTATUS UsbCoreCreateHcdObject(PPCI_DEVICE_OBJECT PDEV, ULONG Flags, PVOID PrivateData, PLOUSINE_DMA_DEVICE DmaDevice, PUSB_HCD_OPERATIONS Operations);
DRIVER_IMPORT SIZE UsbCoreGetEndpointId(PUSB_ENDPOINT_OBJECT EndpointObject);
DRIVER_IMPORT SIZE UsbCoreGetEndpointDeviceAddress(PUSB_ENDPOINT_OBJECT EndpointObject);
DRIVER_IMPORT UINT8 UsbCoreGetEndpointsPipeType(PUSB_ENDPOINT_OBJECT Endpoint);
DRIVER_IMPORT ULONG UsbCoreGetPortFromEndpoint(PUSB_ENDPOINT_OBJECT EndpointObject);
DRIVER_IMPORT UINT8 UsbCoreGetPipeId(PUSB_PIPE_OBJECT Pipe);
DRIVER_IMPORT LOUSTATUS UsbCoreQueueWork(PLOUQ_WORK NewWork);
DRIVER_IMPORT LOUSTATUS UsbCoreInitializeUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject, SIZE Wait);
DRIVER_IMPORT LOUSTATUS UsbCoreDeInitializeUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject);
DRIVER_IMPORT LOUSTATUS UsbCoreFenceUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject);
DRIVER_IMPORT LOUSTATUS UsbCoreSignalUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject);
DRIVER_IMPORT LOUSTATUS UsbCoreRootHubPortDisconnectHotplugEvent(PUSB_HCD_OBJECT HcdDevice, UINT8 Port);
DRIVER_IMPORT LOUSTATUS UsbCoreRootHubPortConnectHotplugEvent(PUSB_HCD_OBJECT HcdDevice, UINT8 Port);
DRIVER_IMPORT BOOLEAN UsbCoreEndpointDeviceHandlingDisconnect(PUSB_ENDPOINT_OBJECT Endpoint);
DRIVER_IMPORT LOUSTATUS UsbCoreGetDeviceConfigurationDescriptor(PUSB_DEVICE_OBJECT UsbDevice, PVOID* DataOut, SIZE* SizeOut, SIZE ConfigurationID);
DRIVER_IMPORT LOUSTATUS UsbCorePutDeviceConfigurationDescriptor(PVOID Data);
DRIVER_IMPORT LOUSTATUS UsbCoreDeviceRequestSetConfiguration(PUSB_DEVICE_OBJECT UsbDevice, UINT8 OutConfig);

#else 

SIZE UsbCoreGetEndpointId(PUSB_ENDPOINT_OBJECT EndpointObject);
SIZE UsbCoreGetEndpointDeviceAddress(PUSB_ENDPOINT_OBJECT EndpointObject);
PUSB_DEVICE_OBJECT UsbCoreGetDeviceFromEndpoint(PUSB_ENDPOINT_OBJECT EndpointObject);

DRIVER_EXPORT LOUSTATUS UsbCoreCreateHcdObject(PPCI_DEVICE_OBJECT PDEV, ULONG Flags, PVOID PrivateData, PLOUSINE_DMA_DEVICE DmaDevice, PUSB_HCD_OPERATIONS Operations);
DRIVER_EXPORT LOUSTATUS UsbCoreDeviceRequestSetAddress(PUSB_DEVICE_OBJECT UsbDevice, UINT8 Address);
DRIVER_EXPORT LOUSTATUS UsbCoreDeviceRequestGetDescriptor(PUSB_DEVICE_OBJECT UsbDevice, UINT8 DescriptorType, UINT8 DescriptorIndex, UINT16 LanguageID, UINT16 DescriptorLength, PVOID Data);
DRIVER_EXPORT UINT8 UsbCoreGetPipeId(PUSB_PIPE_OBJECT Pipe);
DRIVER_EXPORT LOUSTATUS UsbCoreQueueWork(PLOUQ_WORK NewWork);
DRIVER_EXPORT LOUSTATUS UsbCoreInitializeUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject, SIZE Wait);
DRIVER_EXPORT LOUSTATUS UsbCoreDeInitializeUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject);
DRIVER_EXPORT LOUSTATUS UsbCoreFenceUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject);
DRIVER_EXPORT LOUSTATUS UsbCoreSignalUsbEventObject(PLOUSINE_EVENT_OBJECT EventObject);
DRIVER_EXPORT LOUSTATUS UsbCoreRootHubPortDisconnectHotplugEvent(PUSB_HCD_OBJECT HcdDevice, UINT8 Port);
DRIVER_EXPORT LOUSTATUS UsbCoreRootHubPortConnectHotplugEvent(PUSB_HCD_OBJECT HcdDevice, UINT8 Port);
DRIVER_EXPORT BOOLEAN UsbCoreEndpointDeviceHandlingDisconnect(PUSB_ENDPOINT_OBJECT Endpoint);
DRIVER_EXPORT LOUSTATUS UsbCoreGetDeviceConfigurationDescriptor(PUSB_DEVICE_OBJECT UsbDevice, PVOID* DataOut, SIZE* SizeOut, SIZE ConfigurationID);
DRIVER_EXPORT LOUSTATUS UsbCorePutDeviceConfigurationDescriptor(PVOID Data);
DRIVER_EXPORT LOUSTATUS UsbCoreDeviceRequestSetConfiguration(PUSB_DEVICE_OBJECT UsbDevice, UINT8 OutConfig);

#endif

#else //user mode code

#endif

#ifdef __cplusplus
}
#endif
#endif
