using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class InsertNetworkAction : AbstractAction
{
	private INetwork _inw;

	public override string Description => string.Empty;

	public InsertNetworkAction(NWLEditor editor, int iIndexNW, INetwork inw)
		: base(editor, iIndexNW)
	{
		_inw = inw;
	}

	public override object Undo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			if (base.IndexNW < 0)
			{
				modifiableImplObj.RemoveNetwork(modifiableImplObj.NetworkList.Length - 1);
			}
			else
			{
				modifiableImplObj.RemoveNetwork(base.IndexNW);
			}
		}
		return null;
	}

	public override object Redo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			if (base.IndexNW < 0 || modifiableImplObj.NetworkList.Length <= base.IndexNW)
			{
				modifiableImplObj.AppendNetwork(_inw);
			}
			else
			{
				modifiableImplObj.InsertNetwork(base.IndexNW, _inw);
			}
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
	}
}
