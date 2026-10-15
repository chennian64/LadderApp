using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{5C3476A8-05C5-430e-861C-9CFA51D68CA8}")]
[StorageVersion("3.3.0.0")]
public class CFCInputPinWithSetReset : AbstractCFCPin
{
	public override PinDirection Direction => (PinDirection)0;

	public override bool HasSetReset => true;
}
