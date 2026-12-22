package io.github.meiyongai.phi.ui

import android.app.AlertDialog
import android.content.Context
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.widget.LinearLayout
import android.widget.RelativeLayout
import android.widget.ScrollView
import android.widget.Switch
import android.widget.TextView
import android.widget.Toast
import io.github.meiyongai.phi.config.ConfigManager
import io.github.meiyongai.phi.nativebridge.NativeGame

/**
 * 游戏内控制面板视图
 *
 * 按功能分区组织：实时开关、按难度批量调整成绩、存档工具。
 */
class FloatPanelView(
    context: Context,
    private val windowManager: FloatWindowManager
) : LinearLayout(context) {

    private data class ScorePreset(
        val label: String,
        val desc: String,
        val score: Int,
        val acc: Float,
        val fc: Int
    )

    private val scorePresets = listOf(
        ScorePreset("φ", "1000000 / 100% / AP", 1000000, 100.0f, 1),
        ScorePreset("蓝V", "990000 / 99% / FC", 990000, 99.0f, 1),
        ScorePreset("V", "960000 / 96%", 960000, 96.0f, 0),
        ScorePreset("S", "920000 / 92%", 920000, 92.0f, 0),
        ScorePreset("A", "880000 / 88%", 880000, 88.0f, 0),
        ScorePreset("B", "820000 / 82%", 820000, 82.0f, 0),
        ScorePreset("C", "700000 / 70%", 700000, 70.0f, 0),
        ScorePreset("F", "600000 / 60%", 600000, 60.0f, 0),
        ScorePreset("清零", "0 / 0%", 0, 0.0f, 0)
    )

    private val diffOptions = listOf(
        "EZ" to NativeGame.DIFF_EZ,
        "HD" to NativeGame.DIFF_HD,
        "IN" to NativeGame.DIFF_IN,
        "AT" to NativeGame.DIFF_AT,
        "其他" to NativeGame.DIFF_OTHER
    )

    private var selectedDiffMask: Int = NativeGame.DIFF_IN
    private var selectedPresetIndex: Int = 0
    private val diffChips = mutableListOf<Pair<Int, TextView>>()
    private val presetChips = mutableListOf<Pair<Int, TextView>>()
    private lateinit var allDiffChip: TextView

    init {
        orientation = VERTICAL
        gravity = Gravity.CENTER_HORIZONTAL
        setPadding(dpToPx(14), dpToPx(12), dpToPx(14), dpToPx(12))

        background = GradientDrawable().apply {
            setColor(Color.parseColor("#E61E1E28"))
            cornerRadius = dpToPx(18).toFloat()
            setStroke(dpToPx(1), Color.parseColor("#44FFFFFF"))
        }

        // 顶部标题栏
        val headerLayout = RelativeLayout(context).apply {
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                bottomMargin = dpToPx(6)
            }
        }
        headerLayout.addView(TextView(context).apply {
            text = "phi"
            setTextColor(Color.WHITE)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 17f)
            typeface = Typeface.DEFAULT_BOLD
            layoutParams = RelativeLayout.LayoutParams(
                RelativeLayout.LayoutParams.WRAP_CONTENT,
                RelativeLayout.LayoutParams.WRAP_CONTENT
            ).apply {
                addRule(RelativeLayout.ALIGN_PARENT_START, RelativeLayout.TRUE)
                addRule(RelativeLayout.CENTER_VERTICAL, RelativeLayout.TRUE)
            }
        })
        headerLayout.addView(TextView(context).apply {
            text = "✕"
            setTextColor(Color.parseColor("#88FFFFFF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f)
            gravity = Gravity.CENTER
            setPadding(dpToPx(8), dpToPx(2), dpToPx(8), dpToPx(2))
            layoutParams = RelativeLayout.LayoutParams(
                RelativeLayout.LayoutParams.WRAP_CONTENT,
                RelativeLayout.LayoutParams.WRAP_CONTENT
            ).apply {
                addRule(RelativeLayout.ALIGN_PARENT_END, RelativeLayout.TRUE)
                addRule(RelativeLayout.CENTER_VERTICAL, RelativeLayout.TRUE)
            }
            setOnClickListener { windowManager.collapsePanel() }
        })
        addView(headerLayout)
        addView(createDivider())

        // 可滚动主体，避免横屏高度溢出
        val content = LinearLayout(context).apply {
            orientation = VERTICAL
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT)
        }

        // —— 分区 1：实时开关 ——
        content.addView(createSectionLabel("实时功能"))
        content.addView(createSwitchRow("自动打歌", NativeGame.isAutoPlayEnabled()) {
            NativeGame.setAutoPlayEnabled(it)
            ConfigManager.setAutoPlayEnabled(it)
        })
        content.addView(createSwitchRow("一键通关", NativeGame.isFastPassEnabled()) {
            NativeGame.setFastPassEnabled(it)
            ConfigManager.setFastPassEnabled(it)
        })
        content.addView(createSwitchRow("零元购", NativeGame.isFreePurchaseEnabled()) {
            NativeGame.setFreePurchaseEnabled(it)
            ConfigManager.setFreePurchaseEnabled(it)
        })
        content.addView(createSwitchRow("截屏/录屏忽略浮窗", windowManager.isSecureScreenEnabled()) {
            windowManager.setSecureScreenEnabled(it)
            ConfigManager.setSecureScreenEnabled(it)
        })

        content.addView(createDivider())

        // —— 分区 2：批量成绩 ——
        content.addView(createSectionLabel("批量成绩（选择难度与目标评级）"))

        val diffRow = LinearLayout(context).apply {
            orientation = HORIZONTAL
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                topMargin = dpToPx(4)
                bottomMargin = dpToPx(4)
            }
        }
        diffOptions.forEach { (label, bit) ->
            val chip = createChip(label) {
                selectedDiffMask = selectedDiffMask xor bit
                refreshChips()
            }
            diffChips.add(bit to chip)
            diffRow.addView(chip, chipLayoutParams())
        }
        allDiffChip = createChip("全部") {
            selectedDiffMask = if (selectedDiffMask == NativeGame.DIFF_ALL) 0 else NativeGame.DIFF_ALL
            refreshChips()
        }
        diffRow.addView(allDiffChip, chipLayoutParams())
        content.addView(diffRow)

        val presetRow1 = LinearLayout(context).apply {
            orientation = HORIZONTAL
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                topMargin = dpToPx(2)
                bottomMargin = dpToPx(2)
            }
        }
        val presetRow2 = LinearLayout(context).apply {
            orientation = HORIZONTAL
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                topMargin = dpToPx(2)
                bottomMargin = dpToPx(4)
            }
        }
        scorePresets.forEachIndexed { idx, preset ->
            val chip = createChip(preset.label) {
                selectedPresetIndex = idx
                refreshChips()
            }
            presetChips.add(idx to chip)
            val targetRow = if (idx < 5) presetRow1 else presetRow2
            targetRow.addView(chip, chipLayoutParams())
        }
        content.addView(presetRow1)
        content.addView(presetRow2)

        content.addView(createActionButton("应用到所选难度", "#445A8BFF") {
            val mask = selectedDiffMask
            if (mask == 0) {
                Toast.makeText(context, "请至少选择一个难度", Toast.LENGTH_SHORT).show()
                return@createActionButton
            }
            val preset = scorePresets[selectedPresetIndex]
            val diffText = formatDiffMask(mask)
            confirmAndRun(
                title = "批量写入成绩",
                message = "将全部曲目的 [$diffText] 难度设为 ${preset.label}（${preset.desc}）并写入本地存档，此操作不可逆。确认继续？"
            ) {
                NativeGame.requestSetScores(mask, preset.score, preset.acc, preset.fc)
                pollActionResult("已写入 [$diffText] → ${preset.label}", 0)
            }
        })

        content.addView(createDivider())

        // —— 分区 3：存档工具 ——
        content.addView(createSectionLabel("存档工具"))
        content.addView(createActionButton("收集品 100%", "#33FFFFFF") {
            confirmAndRun(
                title = "解锁全部收集品",
                message = "将通过游戏自身接口解锁收集品、头像与曲绘并写入本地存档，此操作不可逆。确认继续？"
            ) {
                NativeGame.requestAction(NativeGame.ACTION_UNLOCK_COLLECTIONS)
                pollActionResult("收集品解锁已执行", 0)
            }
        })

        refreshChips()

        val scrollView = ScrollView(context).apply {
            isVerticalScrollBarEnabled = true
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT)
            addView(content)
        }
        addView(scrollView)
    }

    private fun createSectionLabel(text: String): TextView {
        return TextView(context).apply {
            this.text = text
            setTextColor(Color.parseColor("#99FFFFFF"))
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 11f)
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                topMargin = dpToPx(2)
                bottomMargin = dpToPx(2)
            }
        }
    }

    private fun createSwitchRow(label: String, checked: Boolean, onChange: (Boolean) -> Unit): LinearLayout {
        val sw = Switch(context).apply {
            text = label
            setTextColor(Color.WHITE)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f)
            isChecked = checked
            setOnCheckedChangeListener { _, isChecked -> onChange(isChecked) }
        }
        return LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                topMargin = dpToPx(3)
                bottomMargin = dpToPx(3)
            }
            isClickable = true
            isFocusable = true
            setOnClickListener { sw.toggle() }
            addView(sw, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT))
        }
    }

    private fun createChip(label: String, onClick: () -> Unit): TextView {
        return TextView(context).apply {
            text = label
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 12f)
            gravity = Gravity.CENTER
            setPadding(dpToPx(4), dpToPx(6), dpToPx(4), dpToPx(6))
            isClickable = true
            isFocusable = true
            setOnClickListener { onClick() }
        }
    }

    private fun chipLayoutParams(): LayoutParams {
        return LayoutParams(0, LayoutParams.WRAP_CONTENT, 1f).apply {
            marginStart = dpToPx(2)
            marginEnd = dpToPx(2)
        }
    }

    private fun refreshChips() {
        diffChips.forEach { (bit, view) ->
            styleChip(view, (selectedDiffMask and bit) != 0)
        }
        styleChip(allDiffChip, selectedDiffMask == NativeGame.DIFF_ALL)
        presetChips.forEach { (idx, view) ->
            styleChip(view, idx == selectedPresetIndex)
        }
    }

    private fun styleChip(view: TextView, active: Boolean) {
        view.setTextColor(if (active) Color.WHITE else Color.parseColor("#BBFFFFFF"))
        view.typeface = if (active) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        view.background = GradientDrawable().apply {
            setColor(Color.parseColor(if (active) "#885A8BFF" else "#22FFFFFF"))
            cornerRadius = dpToPx(8).toFloat()
            if (active) setStroke(dpToPx(1), Color.parseColor("#CC88AAFF"))
        }
    }

    private fun formatDiffMask(mask: Int): String {
        if (mask == NativeGame.DIFF_ALL) return "全部"
        val names = mutableListOf<String>()
        diffOptions.forEach { (label, bit) ->
            if ((mask and bit) != 0) names.add(label)
        }
        return names.joinToString("/")
    }

    private fun createActionButton(label: String, bgHex: String, onClick: () -> Unit): TextView {
        return TextView(context).apply {
            text = label
            setTextColor(Color.WHITE)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f)
            typeface = Typeface.DEFAULT_BOLD
            gravity = Gravity.CENTER
            setPadding(dpToPx(12), dpToPx(8), dpToPx(12), dpToPx(8))
            background = GradientDrawable().apply {
                setColor(Color.parseColor(bgHex))
                cornerRadius = dpToPx(10).toFloat()
            }
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT).apply {
                topMargin = dpToPx(4)
                bottomMargin = dpToPx(2)
            }
            isClickable = true
            isFocusable = true
            setOnClickListener { onClick() }
        }
    }

    private fun confirmAndRun(title: String, message: String, onConfirm: () -> Unit) {
        AlertDialog.Builder(context)
            .setTitle(title)
            .setMessage(message)
            .setNegativeButton("取消", null)
            .setPositiveButton("确定") { _, _ -> onConfirm() }
            .show()
    }

    private fun pollActionResult(doneLabel: String, attempt: Int) {
        postDelayed({
            val status = NativeGame.pollActionStatus()
            when {
                status > 0 -> Toast.makeText(context, "$doneLabel（$status 项）", Toast.LENGTH_SHORT).show()
                status < 0 -> Toast.makeText(context, "执行失败（错误码 $status），请确认游戏已进入主界面", Toast.LENGTH_SHORT).show()
                attempt < 30 -> pollActionResult(doneLabel, attempt + 1)
                else -> Toast.makeText(context, "等待主线程超时，请返回游戏界面重试", Toast.LENGTH_SHORT).show()
            }
        }, 100L)
    }

    private fun createDivider(): View {
        return View(context).apply {
            layoutParams = LayoutParams(LayoutParams.MATCH_PARENT, dpToPx(1)).apply {
                topMargin = dpToPx(6)
                bottomMargin = dpToPx(4)
            }
            setBackgroundColor(Color.parseColor("#22FFFFFF"))
        }
    }

    private fun dpToPx(dp: Int): Int {
        return TypedValue.applyDimension(
            TypedValue.COMPLEX_UNIT_DIP,
            dp.toFloat(),
            resources.displayMetrics
        ).toInt()
    }
}
