using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{64BF5F12-0BF6-4934-8BE1-BC454DB759EB}")]
[StorageVersion("3.4.3.0")]
internal sealed class StorageSizeLimit : GenericObject2, IStorageSizeLimit, IFileLimit
{
	[DefaultSerialization("Size")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ulong _ulSize;

	[DefaultSerialization("Unit")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private StorageSizeUnit _unit = (StorageSizeUnit)1024;

	public ulong Size
	{
		get
		{
			return _ulSize;
		}
		set
		{
			_ulSize = value;
		}
	}

	public StorageSizeUnit Unit
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _unit;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_unit = value;
		}
	}

	public FileLimit Type => (FileLimit)2;
}
