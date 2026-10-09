using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class InsertMultipleNetworksAction : AbstractAction
{
	private LList<INetwork> _listNetworks;

	public override string Description => string.Empty;

	public InsertMultipleNetworksAction(NWLEditor editor, int iIndexNW, LList<INetwork> listNetworks)
		: base(editor, iIndexNW)
	{
		_listNetworks = listNetworks;
	}

	public override object Undo()
	{
		INWLImplementationObject modifiableImplObj = GetModifiableImplObj();
		if (modifiableImplObj != null)
		{
			int num = modifiableImplObj.NetworkList.Length;
			base.Adapter.SaveObjectCopy(modifiableImplObj);
			if (!base.Adapter.PresentationConsistencyCheck(modifiableImplObj))
			{
				return null;
			}
			for (int i = 0; i < _listNetworks.Count; i++)
			{
				if (base.IndexNW >= num)
				{
					break;
				}
				if (base.IndexNW == -1)
				{
					base.Adapter.RemoveNetworkWithoutUpdate(modifiableImplObj, num - 1);
				}
				else
				{
					base.Adapter.RemoveNetworkWithoutUpdate(modifiableImplObj, base.IndexNW);
				}
				num--;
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
			for (int i = 0; i < _listNetworks.Count; i++)
			{
				if (base.IndexNW < 0 || modifiableImplObj.NetworkList.Length <= base.IndexNW + i)
				{
					base.Adapter.AppendNetworkWithoutUpdate(modifiableImplObj, _listNetworks[i]);
				}
				else
				{
					base.Adapter.InsertNetworkWithoutUpdate(modifiableImplObj, base.IndexNW + i, _listNetworks[i]);
				}
			}
			base.Adapter.TriggerUpdate(modifiableImplObj);
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
	}
}
