using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{23323108-D8B8-4620-8B35-6925A5D5DE21}")]
[StorageVersion("3.4.3.0")]
internal sealed class NameGuidReference : GenericObject2
{
	[DefaultSerialization("Guid")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private Guid _gdObject;

	[DefaultSerialization("Name")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stName;

	internal Guid Guid => _gdObject;

	internal string Name => _stName;

	public NameGuidReference()
	{
	}

	internal NameGuidReference(Guid gdObject, string stName)
	{
		_gdObject = gdObject;
		_stName = stName;
	}
}
