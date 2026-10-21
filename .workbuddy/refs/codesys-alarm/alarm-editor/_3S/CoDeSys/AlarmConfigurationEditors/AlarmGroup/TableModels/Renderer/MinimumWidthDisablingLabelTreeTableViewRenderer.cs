using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Renderer;

internal sealed class MinimumWidthDisablingLabelTreeTableViewRenderer : ColumnWidthPreservingTreeTableRenderer
{
	private int _iMinWidth;

	private IAlarmGroupObjectModel _alarmGroupObjectModel;

	internal MinimumWidthDisablingLabelTreeTableViewRenderer(int iMinWidth, IAlarmGroupObjectModel alarmGroupObjectModel)
		: base(bPathEllipses: false)
	{
		_iMinWidth = iMinWidth;
		_alarmGroupObjectModel = alarmGroupObjectModel;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (IsStoredColumnWidthAvailable(node, nColumnIndex))
		{
			return base.GetPreferredWidth(node, nColumnIndex, g);
		}
		int preferredWidth = base.GetPreferredWidth(node, nColumnIndex, g);
		if (_iMinWidth < preferredWidth)
		{
			return preferredWidth;
		}
		return _iMinWidth;
	}

	protected override Brush GetForeColorBrush(TreeTableViewNode node, int nColumnIndex)
	{
		if (!_alarmGroupObjectModel.TextListAdapter.Available)
		{
			return new SolidBrush(Color.DarkGray);
		}
		return base.GetForeColorBrush(node, nColumnIndex);
	}
}
