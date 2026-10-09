using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class RemoveMultipleNetworksAction : AbstractAction
{
	private INetwork[] _networksOld;

	private int[] _nIndexes;

	public override string Description => string.Empty;

	public RemoveMultipleNetworksAction(NWLEditor editor, LList<int> listIndexNW)
		: base(editor, (listIndexNW.Count > 0) ? listIndexNW[0] : 0)
	{
		_nIndexes = listIndexNW.ToArray();
		INWLImplementationObject implementationObject = base.Editor.GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			_networksOld = (INetwork[])(object)new INetwork[listIndexNW.Count];
			for (int i = 0; i < _nIndexes.Length; i++)
			{
				_networksOld[i] = implementationObject.GetNetwork(_nIndexes[i]);
			}
		}
	}

	public override object Undo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null && _networksOld != null)
		{
			base.Adapter.SaveObjectCopy(modifiableImplObj);
			if (!base.Adapter.PresentationConsistencyCheck(modifiableImplObj))
			{
				return null;
			}
			for (int i = 0; i < _nIndexes.Length; i++)
			{
				if (modifiableImplObj.NetworkList.Length <= _nIndexes[i])
				{
					base.Adapter.AppendNetworkWithoutUpdate(modifiableImplObj, _networksOld[i]);
				}
				else
				{
					base.Adapter.InsertNetworkWithoutUpdate(modifiableImplObj, _nIndexes[i], _networksOld[i]);
				}
			}
			base.Adapter.TriggerUpdate(modifiableImplObj);
		}
		return null;
	}

	public override object Redo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			base.Adapter.SaveObjectCopy(modifiableImplObj);
			if (!base.Adapter.PresentationConsistencyCheck(modifiableImplObj))
			{
				return null;
			}
			for (int num = _nIndexes.Length - 1; num >= 0; num--)
			{
				base.Adapter.RemoveNetworkWithoutUpdate(modifiableImplObj, _nIndexes[num]);
			}
			base.Adapter.TriggerUpdate(modifiableImplObj);
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
	}
}
