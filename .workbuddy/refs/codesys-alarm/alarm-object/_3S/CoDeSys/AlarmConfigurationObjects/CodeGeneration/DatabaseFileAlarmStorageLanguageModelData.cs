using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

[TypeGuid("{A4A9AA93-A983-4916-B80B-1C22588622EA}")]
[StorageVersion("3.4.4.0")]
internal sealed class DatabaseFileAlarmStorageLanguageModelData : GenericObject2
{
	[DefaultSerialization("FbInstanceGuid")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _fbInstanceGuid = Guid.NewGuid();

	[DefaultSerialization("GetSubDirectoryGuid")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetSubDirectoryGuid = Guid.NewGuid();

	[DefaultSerialization("GetFileLimitGuid")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetFileLimitGuid = Guid.NewGuid();

	[DefaultSerialization("GetMaxRecordCountGuid")]
	[StorageVersion("3.4.4.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _methodGetMaxRecordCountGuid = Guid.NewGuid();

	internal Guid FbInstanceGuid => _fbInstanceGuid;

	internal Guid MethodGetSubDirectoryGuid => _methodGetSubDirectoryGuid;

	internal Guid MethodGetFileLimitGuid => _methodGetFileLimitGuid;

	internal Guid MethodGetMaxRecordCountGuid => _methodGetMaxRecordCountGuid;
}
