using System;
using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

public abstract class BaseSFCCommand
{
	public abstract string Name { get; }

	public string ToolTipText => Name;

	public virtual Icon LargeIcon => SmallIcon;

	public virtual bool Enabled => Common.FocusedSFCEditor != null;

	public virtual Icon SmallIcon => null;

	public Guid Category => SFCCommandCategory.TypeGuid;

	public string[] CreateBatchArguments()
	{
		return new string[0];
	}

	public virtual bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			return Common.FocusedSFCEditor != null;
		}
		return Common.IsEditingSFCObject;
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
