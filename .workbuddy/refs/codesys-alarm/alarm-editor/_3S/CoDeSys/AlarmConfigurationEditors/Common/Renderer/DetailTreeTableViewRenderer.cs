using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;

internal sealed class DetailTreeTableViewRenderer : ProblemIndicatingTreeTableViewRenderer
{
	private string _stMessageForEmptyRow;

	internal DetailTreeTableViewRenderer(int iMinWidth, bool bDisabled, string stMessageForEmptyRow)
		: base(iMinWidth, bDisabled)
	{
		_stMessageForEmptyRow = stMessageForEmptyRow;
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		if (!(node.CellValues[nColumnIndex] is IDetailAdapter detailAdapter))
		{
			return true;
		}
		return detailAdapter.Incomplete;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			return;
		}
		IDetailAdapter detailAdapter = node.CellValues[nColumnIndex] as IDetailAdapter;
		Brush brush = null;
		string text = null;
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		if (detailAdapter == null)
		{
			object obj = node.CellValues[1];
			IObservationType val = (IObservationType)((obj is IObservationType) ? obj : null);
			if (val == null)
			{
				brush = new SolidBrush(Color.DarkGray);
				text = ProblemIndicatingTreeTableViewRenderer.GetTruncatedText(_stMessageForEmptyRow, bounds.Width, view.Font);
				g.DrawString(text, view.Font, brush, bounds.Left, bounds.Top);
			}
		}
		else
		{
			brush = GetForeColorBrush(node, nColumnIndex);
			text = GetTruncatedText(view, node, nColumnIndex, bounds.Width);
			g.DrawString(text, view.Font, brush, bounds.Left, bounds.Top);
			DrawCellProblemIndicating(node, nColumnIndex, g);
		}
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is IDetailAdapter detailAdapter))
		{
			return base.ConvertToString(value);
		}
		return detailAdapter.Details;
	}
}
