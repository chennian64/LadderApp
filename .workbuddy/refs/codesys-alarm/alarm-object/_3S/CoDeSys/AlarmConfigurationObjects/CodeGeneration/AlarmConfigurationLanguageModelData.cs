using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

[TypeGuid("{9629E84E-106C-4356-9207-C214A88A8615}")]
[StorageVersion("3.4.3.0")]
internal sealed class AlarmConfigurationLanguageModelData : GenericObject2
{
	[DefaultSerialization("FbInstanceGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbInstanceGuid = Guid.NewGuid();

	[DefaultSerialization("FB_InitGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_InitGuid = Guid.NewGuid();

	[DefaultSerialization("FB_ExitGuid")]
	[StorageVersion("3.5.6.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_ExitGuid = Guid.NewGuid();

	[DefaultSerialization("FB_ReinitGuid")]
	[StorageVersion("3.5.6.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_ReinitGuid = Guid.NewGuid();

	[DefaultSerialization("GetStorageGuid")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetStorageGuid = Guid.NewGuid();

	[DefaultSerialization("HasStorageGuid")]
	[StorageVersion("3.5.1.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodHasStorageGuid = Guid.NewGuid();

	[DefaultSerialization("GVLGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _gvlGuid = Guid.NewGuid();

	[DefaultSerialization("AlarmgroupIDEnumGuid")]
	[StorageVersion("3.5.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _alarmgroupIDEnumGuid = Guid.NewGuid();

	[DefaultSerialization("AlarmgroupInternalIDEnumGuid")]
	[StorageVersion("3.5.3.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _alarmgroupInternalIDEnumGuid = Guid.NewGuid();

	[DefaultSerialization("AlarmclassInternalIDEnumGuid")]
	[StorageVersion("3.5.3.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _alarmclassInternalIDEnumGuid = Guid.NewGuid();

	internal Guid FbInstanceGuid => _fbInstanceGuid;

	internal Guid MethodFB_InitGuid => _methodFB_InitGuid;

	internal Guid MethodFB_ReinitGuid => _methodFB_ReinitGuid;

	internal Guid MethodFB_ExitGuid => _methodFB_ExitGuid;

	internal Guid MethodGetStorageGuid => _methodGetStorageGuid;

	internal Guid MethodHasStorageGuid => _methodHasStorageGuid;

	internal Guid GVLGuid => _gvlGuid;

	internal Guid AlarmgroupIDEnumGuid => _alarmgroupIDEnumGuid;

	internal Guid AlarmgroupInternalIDEnumGuid => _alarmgroupInternalIDEnumGuid;

	internal Guid AlarmclassInternalIDEnumGuid => _alarmclassInternalIDEnumGuid;
}
