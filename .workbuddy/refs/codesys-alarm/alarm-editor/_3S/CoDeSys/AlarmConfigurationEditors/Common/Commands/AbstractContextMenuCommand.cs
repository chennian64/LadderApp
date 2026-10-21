using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;

internal abstract class AbstractContextMenuCommand : IStandardCommand, ICommand
{
	public abstract string[] BatchCommand { get; }

	public Guid Category => Utils.GetTypeGuid(typeof(AlarmConfigCommandCategory));

	public abstract string Description { get; }

	public virtual bool Enabled => true;

	public Icon LargeIcon => null;

	public abstract string Name { get; }

	public abstract Icon SmallIcon { get; }

	public string ToolTipText => Name;

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}

	public abstract void ExecuteBatch(string[] arguments);

	public abstract bool IsVisible(bool bContextMenu);

	public virtual string[] CreateBatchArguments()
	{
		return new string[0];
	}
}
