using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class RemoveILLinesAction : AbstractAction
{
	private int _iILLineIndex;

	private LList<IILStatement> _ilLines;

	public override string Description => string.Empty;

	public RemoveILLinesAction(NWLEditor editor, int iIndexNW, int iILLineIndex, int nNumber)
		: base(editor, iIndexNW)
	{
		_iILLineIndex = iILLineIndex;
		INWLImplementationObject implementationObject = base.Editor.GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		INetwork network = implementationObject.GetNetwork(base.IndexNW);
		INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
		if (val != null)
		{
			_ilLines = new LList<IILStatement>();
			for (int i = 0; i < nNumber; i++)
			{
				_ilLines.Add(val.GetILLine(i + _iILLineIndex));
			}
		}
	}

	public override object Undo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			INetwork network = modifiableImplObj.GetNetwork(base.IndexNW);
			INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
			if (val != null)
			{
				for (int i = 0; i < _ilLines.Count; i++)
				{
					val.InsertILLine(i + _iILLineIndex, _ilLines[i]);
				}
				modifiableImplObj.ReplaceNetwork(base.IndexNW, (INetwork)(object)val);
				val.FBDValid = base.FBDValid;
				val.ILValid = base.ILValid;
			}
		}
		return null;
	}

	public override object Redo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			INetwork network = modifiableImplObj.GetNetwork(base.IndexNW);
			INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
			if (val != null)
			{
				InvalidateLanguage(val);
				for (int i = 0; i < _ilLines.Count; i++)
				{
					val.RemoveILLine(_iILLineIndex);
				}
				modifiableImplObj.ReplaceNetwork(base.IndexNW, (INetwork)(object)val);
			}
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
		base.Adapter.InvalidateFBD(inwil);
	}
}
