using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterSafetyOperand
{
	void SetOperandEmptyPin(IOperand iop, bool value);

	void SetOperandEmptyPinIfParentIsBox(IOperand iop, bool value, INetwork inw);

	void SetItemSafe(INWLItem item, bool bSafe);

	bool GetItemSafe(INWLItem item);
}
