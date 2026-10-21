using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{09113B45-ACB8-4910-8ACD-1982334B8CE4}")]
[StorageVersion("3.4.3.0")]
internal sealed class CountRecordsLimit : GenericObject2, ICountRecordsLimit, IFileLimit
{
	[DefaultSerialization("CountRecords")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ulong _ulCountRecords;

	public ulong CountRecords
	{
		get
		{
			return _ulCountRecords;
		}
		set
		{
			_ulCountRecords = value;
		}
	}

	public FileLimit Type => (FileLimit)1;
}
