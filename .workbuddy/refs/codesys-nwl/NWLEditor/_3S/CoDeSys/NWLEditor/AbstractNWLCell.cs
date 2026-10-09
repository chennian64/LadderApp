using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractNWLCell : GfxCell
{
	protected long _nItemId;

	public long GetItemId => _nItemId;

	public IAdapter Adapter
	{
		get
		{
			if (base.Control.Parent is NWLEditor nWLEditor)
			{
				return nWLEditor.Adapter;
			}
			if (base.Control.Parent is NWLViewer)
			{
				return (base.Control.Parent as NWLViewer).Adapter;
			}
			return null;
		}
	}

	public AbstractNWLCell()
	{
		_nItemId = -1L;
	}

	public AbstractNWLCell(long nItemId)
	{
		_nItemId = nItemId;
	}
}
