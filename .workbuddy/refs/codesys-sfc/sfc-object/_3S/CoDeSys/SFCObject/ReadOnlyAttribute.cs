using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{C409A458-A77A-4dc3-9AAB-A593A46A60A0}")]
[StorageVersion("3.3.0.0")]
public abstract class ReadOnlyAttribute : GenericObject2
{
	protected bool _bReadOnlyInst;

	public override void AfterClone()
	{
		((GenericObject)this).AfterClone();
		_bReadOnlyInst = true;
	}

	public override void AfterDeserialize()
	{
		((GenericObject)this).AfterDeserialize();
		_bReadOnlyInst = true;
	}

	protected void CheckReadOnly()
	{
		if (_bReadOnlyInst)
		{
			throw new InvalidOperationException("Object is read only!");
		}
	}
}
