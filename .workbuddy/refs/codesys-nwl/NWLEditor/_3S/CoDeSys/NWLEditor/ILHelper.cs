using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class ILHelper
{
	public static NWLILTextCell GetOperatorCell(INetworkWithIL inwil, NWLILTextCell cellOperand)
	{
		if (inwil != null && cellOperand != null)
		{
			IILStatement iLLine = inwil.GetILLine(cellOperand.LineNum);
			foreach (GfxCell cell in cellOperand.Parent.Cells)
			{
				if (cell is NWLILTextCell nWLILTextCell && cellOperand != nWLILTextCell && cell.Tag != null && cell.Tag is long)
				{
					long num = NWLElementPosition.Combine(((INWLItem)iLLine).Id, 0L);
					if ((long)nWLILTextCell.Tag == num)
					{
						return nWLILTextCell;
					}
				}
			}
		}
		return null;
	}
}
