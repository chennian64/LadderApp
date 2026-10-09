using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class RemoveNetworkAction : AbstractAction
{
	private INetwork _inwOld;

	public override string Description => string.Empty;

	public RemoveNetworkAction(NWLEditor editor, int iIndexNW)
		: base(editor, iIndexNW)
	{
		INWLImplementationObject implementationObject = base.Editor.GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			_inwOld = implementationObject.GetNetwork(iIndexNW);
		}
	}

	public override object Undo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			if (modifiableImplObj.NetworkList.Length <= base.IndexNW)
			{
				modifiableImplObj.AppendNetwork(_inwOld);
			}
			else
			{
				modifiableImplObj.InsertNetwork(base.IndexNW, _inwOld);
			}
		}
		return null;
	}

	public override object Redo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			modifiableImplObj.RemoveNetwork(base.IndexNW);
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
	}
}
