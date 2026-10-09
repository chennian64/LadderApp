using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterPaint
{
	string BuildCommentString(string stSource, int iFixedOperandWidth, int iMaxLines);

	bool PaintBoxSafe(IBoxTreeBox ibtb);
}
