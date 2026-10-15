using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{65582D84-CF18-4ca0-BE59-BF5A3D00B8F8}")]
[StorageVersion("3.3.0.0")]
public class CFCOutputPin : AbstractCFCPin
{
	public override PinDirection Direction => (PinDirection)1;

	public override bool HasSetReset => false;
}
