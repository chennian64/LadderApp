using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Renderer;

internal sealed class MessageTreeTableViewRenderer : ProblemIndicatingTreeTableViewRenderer, ITreeTableViewRenderer2, ITreeTableViewRenderer
{
	private const string LINEFEED = "\r\n";

	private static readonly Bitmap LINEFEED_BITMAP;

	private static readonly int LINEFEED_BITMAP_WIDTH;

	private IAlarmGroupObjectModel _alarmGroupObjectModel;

	private bool _bOptional;

	static MessageTreeTableViewRenderer()
	{
		LINEFEED_BITMAP = APEnvironment.Engine.ResourceManager.GetBitmap(typeof(MessageTreeTableViewRenderer), "_3S.CoDeSys.AlarmConfigurationEditors.Resources.Linefeed.png");
		LINEFEED_BITMAP_WIDTH = LINEFEED_BITMAP.Size.Width;
	}

	internal MessageTreeTableViewRenderer(int iMinWidth, IAlarmGroupObjectModel alarmGroupObjectModel, bool bOptional)
		: base(iMinWidth, bDisabled: false)
	{
		_alarmGroupObjectModel = alarmGroupObjectModel;
		_bOptional = bOptional;
	}

	protected override bool ExistsProblem(TreeTableViewNode node, int nColumnIndex)
	{
		if (!(node.CellValues[nColumnIndex] is ITextListRowAdapter textListRowAdapter))
		{
			return true;
		}
		if (TextListRowState.NotExisting == textListRowAdapter.State)
		{
			return true;
		}
		if (string.IsNullOrEmpty(textListRowAdapter.Default))
		{
			return !_bOptional;
		}
		return false;
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view == null || !(node.CellValues[nColumnIndex] is ITextListRowAdapter))
		{
			return;
		}
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		using Brush brush = GetForeColorBrush(node, nColumnIndex);
		string stProblemText = Strings.PleaseEnterText_Text;
		if (!_alarmGroupObjectModel.TextListAdapter.Available)
		{
			stProblemText = Strings.TextListNotFound2_Error;
		}
		if (_bOptional)
		{
			stProblemText = string.Empty;
		}
		string truncatedText = GetTruncatedText(view, node, nColumnIndex, bounds.Width, stProblemText);
		int num = -1;
		if (!string.IsNullOrEmpty(truncatedText))
		{
			num = truncatedText.IndexOf("\r\n");
		}
		if (0 > num)
		{
			g.DrawString(truncatedText, view.Font, brush, bounds.Left, bounds.Top);
			DrawCellProblemIndicating(node, nColumnIndex, g);
			return;
		}
		truncatedText = truncatedText.Substring(0, num);
		int iColWidth = bounds.Width - LINEFEED_BITMAP_WIDTH;
		truncatedText = GetTruncatedText(view, node, nColumnIndex, iColWidth, truncatedText, null);
		g.DrawString(truncatedText, view.Font, brush, bounds.Left, bounds.Top);
		DrawIconRightJustified(LINEFEED_BITMAP, node, nColumnIndex, g);
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is ITextListRowAdapter textListRowAdapter))
		{
			return base.ConvertToString(value);
		}
		return textListRowAdapter.Default;
	}

	public override string GetStringRepresentation(TreeTableViewNode node, int nColumnIndex)
	{
		object obj = node.CellValues[nColumnIndex];
		if (obj == null)
		{
			return base.GetStringRepresentation(node, nColumnIndex);
		}
		return ConvertToString(obj);
	}

	public bool NeedsTooltip(TreeTableViewNode node, int nColumnIndex)
	{
		return GetStringRepresentation(node, nColumnIndex).Contains("\r\n");
	}
}
