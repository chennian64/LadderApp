namespace _3S.CoDeSys.SFCEditor;

public abstract class SFCParentMonitoringTextCell : SFCTextCell
{
	public override bool OnlineActive
	{
		get
		{
			if (base.Parent is SFCCell sFCCell)
			{
				return sFCCell.OnlineActive;
			}
			return false;
		}
	}

	public SFCParentMonitoringTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}
}
