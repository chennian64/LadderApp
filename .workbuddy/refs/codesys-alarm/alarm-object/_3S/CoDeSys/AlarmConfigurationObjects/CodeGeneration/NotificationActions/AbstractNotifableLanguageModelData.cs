using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;

[TypeGuid("{68C0CF7E-4411-4767-85B7-183E72530D00}")]
[StorageVersion("3.4.3.0")]
internal sealed class AbstractNotifableLanguageModelData : GenericObject2
{
	[DefaultSerialization("FbInstanceGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbInstanceGuid = Guid.NewGuid();

	[DefaultSerialization("ExecuteGuid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodExecuteGuid = Guid.NewGuid();

	internal Guid FbInstanceGuid => _fbInstanceGuid;

	internal Guid MethodExecuteGuid => _methodExecuteGuid;
}
