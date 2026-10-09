using System;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class ReplaceNetworkAction : AbstractAction
{
	private INetwork _inw;

	private INetwork _inwOld;

	public override string Description => string.Empty;

	public ReplaceNetworkAction(NWLEditor editor, int iIndexNW, INetwork inw)
		: base(editor, iIndexNW)
	{
		_inw = inw;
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
			modifiableImplObj.ReplaceNetwork(base.IndexNW, _inwOld);
			base.Editor.Select(((INWLItem)_inwOld).Id, 0);
			if (_inwOld is ICloneable cloneable)
			{
				ref INetwork inwOld = ref _inwOld;
				object obj = cloneable.Clone();
				inwOld = (INetwork)((obj is INetwork) ? obj : null);
			}
		}
		return null;
	}

	public override object Redo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			modifiableImplObj.ReplaceNetwork(base.IndexNW, _inw);
			INetwork network = modifiableImplObj.GetNetwork(base.IndexNW);
			InvalidateLanguage((INetworkWithIL)(object)((network is INetworkWithIL) ? network : null));
			if (_inw is ICloneable cloneable)
			{
				ref INetwork inw = ref _inw;
				object obj = cloneable.Clone();
				inw = (INetwork)((obj is INetwork) ? obj : null);
			}
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
		if (inwil != null)
		{
			if (inwil.ILActive)
			{
				base.Adapter.InvalidateFBD(inwil);
			}
			else
			{
				base.Adapter.InvalidateIL(inwil);
			}
		}
	}
}
