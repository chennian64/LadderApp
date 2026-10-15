using System;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class PagesClipboardContentCollector : AbstractClipboardContentCollector
{
	private PageSelectionAdapter _adapter;

	internal PagesClipboardContentCollector(PageSelectionAdapter adapter)
	{
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
	}

	protected override bool IsSelected(ICFCElement element)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		if (element is ICFCElement2)
		{
			return IsSelected(((ICFCElement2)element).OwningPage);
		}
		return false;
	}

	protected override bool IsSelected(ICFCPage page)
	{
		if (_adapter.SelectedPageIds != null)
		{
			long[] selectedPageIds = _adapter.SelectedPageIds;
			foreach (long num in selectedPageIds)
			{
				if (((ICFCItem)page).Id == num)
				{
					return true;
				}
			}
		}
		return false;
	}
}
