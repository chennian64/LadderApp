using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

[TypeGuid("{88C58489-27F3-4716-8D69-2E873ECB2A7C}")]
[StorageVersion("3.4.3.0")]
internal sealed class AlarmClassLanguageModelData : GenericObject2
{
	[DefaultSerialization("FbInstanceGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbInstanceGuid = Guid.NewGuid();

	[DefaultSerialization("SetAlarmNotifiablesGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodSetAlarmNotifiablesGuid = Guid.NewGuid();

	[DefaultSerialization("SetDisplayOptionsGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodSetDisplayOptionsGuid = Guid.NewGuid();

	[DefaultSerialization("FB_InitGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_InitGuid = Guid.NewGuid();

	[DefaultSerialization("FB_ReinitGuid")]
	[StorageVersion("3.5.6.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodFB_ReinitGuid = Guid.NewGuid();

	internal Guid FbInstanceGuid => _fbInstanceGuid;

	internal Guid MethodSetAlarmNotifiablesGuid => _methodSetAlarmNotifiablesGuid;

	internal Guid MethodSetDisplayOptionsGuid => _methodSetDisplayOptionsGuid;

	internal Guid MethodFB_InitGuid => _methodFB_InitGuid;

	internal Guid MethodFB_ReinitGuid => _methodFB_ReinitGuid;
}
